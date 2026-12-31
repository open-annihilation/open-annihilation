// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/match/sim_records.hpp"

#include "oa/netgame/player_slots.hpp"
#include "oa/netgame/records.hpp"

#include <bit>
#include <iterator>
#include <optional>

namespace oa::netgame::match {
namespace {

FeatureRecordLink& link_of(void* link) {
    return *static_cast<FeatureRecordLink*>(link);
}

bool networked(const FeatureRecordLink& link) {
    return link.networked != nullptr && link.networked(link.context);
}

void send_feature_record(
    const FeatureRecordLink& link,
    WideFeatureAction wide_action,
    uint8_t narrow_action,
    uint16_t weapon,
    int32_t x,
    int32_t z,
    bool to_host,
    uint8_t sender
) {
    if (link.send == nullptr)
        return;
    if (link.wide) {
        const auto id = wide_action == WideFeatureAction::weapon_hit ? weapon : uint16_t{0};
        const auto record = encode_wide_feature_record(wide_action, id, x, z);
        link.send(link.context, record.data(), record.size(), to_host, sender);
        return;
    }
    const auto record = encode_feature_record(narrow_action, x, z);
    link.send(link.context, record.data(), record.size(), to_host, sender);
}

} // namespace

std::array<uint8_t, unit_flags_record_bytes>
encode_unit_flags_record(uint16_t unit, uint8_t flags) noexcept {
    UnitStateFlagsRecord record{};
    record.unit_index = unit;
    record.state_mask = flags;
    std::array<uint8_t, unit_flags_record_bytes> bytes{};
    (void)encode_record(record, bytes.data(), bytes.size(), nullptr);
    return bytes;
}

std::array<uint8_t, unit_killed_record_bytes> encode_unit_killed_record(
    const World& world, uint16_t unit, uint8_t kind, int8_t killed_percent, uint8_t wreck_level
) noexcept {
    UnitKilledRecord record{};
    record.unit_index = unit;
    record.attacker_owner_id = no_player_id;
    if (const auto* u = world_unit_at(&world, unit)) {
        record.attacker_owner_id = player_slot_id(world.game, u->last_attacker_owner);
        record.attacker_unit_index = static_cast<uint16_t>(u->last_attacker_id);
    }
    record.killed_percent = killed_percent;
    record.kind_and_wreck_level = static_cast<uint8_t>(
        (kind << unit_killed_kind_shift) | (wreck_level & unit_killed_wreck_level_mask)
    );
    std::array<uint8_t, unit_killed_record_bytes> bytes{};
    (void)encode_record(record, bytes.data(), bytes.size(), nullptr);
    return bytes;
}

namespace {

// Where unit_settings_word keeps each setting.
constexpr uint32_t settings_mark_mask = 0xe000;
constexpr uint32_t settings_mark = 0xa000;
constexpr uint32_t settings_orders_mask = 0x000f;
constexpr uint32_t settings_cloak = 0x0010;
constexpr uint32_t settings_state_shift = 5;
constexpr uint32_t settings_word_shift = 16;

} // namespace

uint16_t unit_settings_word(const sim::unit_activation::UnitSettings& settings) noexcept {
    return static_cast<uint16_t>(
        settings_mark |
        ((settings.orders >> OA_UNIT_FLAG_MOVE_ORDER_SHIFT) & settings_orders_mask) |
        ((settings.orders & OA_UNIT_FLAG_CLOAK_RUNNING) != 0 ? settings_cloak : 0u) |
        (static_cast<uint32_t>(settings.state_flags) << settings_state_shift)
    );
}

std::optional<sim::unit_activation::UnitSettings>
transferred_settings(const UnitTransferRecord& record) noexcept {
    const uint32_t word = static_cast<uint32_t>(record.health) >> settings_word_shift;
    if ((word & settings_mark_mask) != settings_mark)
        return std::nullopt;
    sim::unit_activation::UnitSettings settings{
        ((word & settings_orders_mask) << OA_UNIT_FLAG_MOVE_ORDER_SHIFT) |
            ((word & settings_cloak) != 0 ? OA_UNIT_FLAG_CLOAK_RUNNING : 0u),
        static_cast<uint8_t>(word >> settings_state_shift)
    };
    if (!sim::unit_activation::standing_orders_valid(settings.orders))
        return std::nullopt;
    return settings;
}

UnitTransferRecord unit_transfer_record(
    const Unit& unit, uint32_t new_owner_id, const sim::unit_activation::UnitSettings* settings
) noexcept {
    UnitTransferRecord record{};
    record.unit_index = unit.id;
    record.new_owner_id = new_owner_id;
    record.build_remaining = static_cast<int32_t>(unit.build_remaining);
    record.health = unit.health;
    if (settings != nullptr)
        record.health = std::bit_cast<int32_t>(
            static_cast<uint32_t>(static_cast<uint16_t>(unit.health)) |
            static_cast<uint32_t>(unit_settings_word(*settings)) << settings_word_shift
        );
    record.bank_heading = static_cast<uint16_t>(unit.bank) |
                          (static_cast<uint32_t>(static_cast<uint16_t>(unit.heading)) << 16);
    record.pitch = static_cast<uint16_t>(unit.pitch);
    // Every slot's stockpile goes by the first slot's weapon, as in 3.1c.
    if ((unit.weapons[0].flags & OA_UNIT_WEAPON_ENABLED) != 0)
        for (std::size_t slot = 0; slot < std::size(record.weapon_stockpiles); ++slot)
            record.weapon_stockpiles[slot] = unit.weapons[slot].stockpile;
    return record;
}

std::array<uint8_t, feature_record_bytes>
encode_feature_record(uint8_t action, int32_t cell_x, int32_t cell_z) noexcept {
    FeatureEventRecord record{};
    record.action = action;
    record.x = static_cast<uint16_t>(cell_x);
    record.y = static_cast<uint16_t>(cell_z);
    std::array<uint8_t, feature_record_bytes> bytes{};
    (void)encode_record(record, bytes.data(), bytes.size(), nullptr);
    return bytes;
}

std::array<uint8_t, wide_feature_record_bytes> encode_wide_feature_record(
    WideFeatureAction action, uint16_t weapon, int32_t cell_x, int32_t cell_z
) noexcept {
    WideFeatureEventRecord record{};
    record.action = static_cast<uint8_t>(action);
    record.weapon_id = action == WideFeatureAction::weapon_hit ? weapon : uint16_t{0};
    record.x = static_cast<uint16_t>(cell_x);
    record.y = static_cast<uint16_t>(cell_z);
    std::array<uint8_t, wide_feature_record_bytes> bytes{};
    (void)encode_record(record, bytes.data(), bytes.size(), nullptr);
    return bytes;
}

bool feature_hit_elsewhere(void* context, uint16_t weapon_id, int32_t cell_x, int32_t cell_z) {
    auto& link = link_of(context);
    if (!networked(link))
        return false;
    auto* world = link.world;
    const auto* viewpoint = world_player(world, world->game.viewpoint_player);
    const auto* info = viewpoint != nullptr ? world_player_info(world, viewpoint) : nullptr;
    if (info != nullptr && (info->role & lobby_role_feature_authority) != 0)
        return false;
    // 3.1c's record holds one byte, so a weapon past 255 goes out as its low byte.
    send_feature_record(
        link,
        WideFeatureAction::weapon_hit,
        static_cast<uint8_t>(weapon_id),
        weapon_id,
        cell_x,
        cell_z,
        true,
        no_player_slot
    );
    return true;
}

void feature_changed(
    void* context,
    sim::feature_runtime::FeatureChange change,
    int32_t cell_x,
    int32_t cell_z,
    const Unit* reclaimer
) {
    auto& link = link_of(context);
    switch (change) {
    case sim::feature_runtime::FeatureChange::ignited:
        send_feature_record(
            link,
            WideFeatureAction::tree_burn,
            feature_action_tree_burn,
            0,
            cell_x,
            cell_z,
            false,
            no_player_slot
        );
        break;
    case sim::feature_runtime::FeatureChange::destroyed:
        if (networked(link))
            send_feature_record(
                link,
                WideFeatureAction::queue_event,
                feature_action_queue_event,
                0,
                cell_x,
                cell_z,
                false,
                no_player_slot
            );
        break;
    case sim::feature_runtime::FeatureChange::reclaimed:
    case sim::feature_runtime::FeatureChange::resurrected:
        if (networked(link))
            send_feature_record(
                link,
                WideFeatureAction::queue_event_flagged,
                feature_action_queue_event_flagged,
                0,
                cell_x,
                cell_z,
                false,
                reclaimer != nullptr ? reclaimer->owner_index : no_player_slot
            );
        break;
    }
}

} // namespace oa::netgame::match
