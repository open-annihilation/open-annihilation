// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit rules a mod sets that keep state of their own: the reuse delay of
// unit slots (units.id-reuse-delay), the sea occupy code units are created
// with (units.water-state-rules) and the facing buildings are placed in
// (units.build-rotation), the blasts of units killed while carried
// (units.transported-explode-as), each player's patrol reclaim shares
// (orders.patrol-reclaim-thresholds) and a factory's repeat and pause
// (orders.factory-repeat).
#include "oa/sim/match_runtime.hpp"

#include "oa/sim/match_runtime/construction_orders.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <span>

namespace oa::sim::match_runtime {
namespace {

// The largest footprint side a building may turn with.
constexpr int32_t turned_footprint_limit = 32;

// The facing a heading points: the quarter of a turn that holds the heading
// plus 0xA000, so that south spans 0x6000 to 0x9fff.
constexpr uint16_t facing_heading_offset = 0xa000;
constexpr unsigned facing_heading_shift = 14;

// A rule-state table's name for the slot reuse ticks.
constexpr const char* slot_reuse_table = "unit-slot-reuse";
// And for the queues places wait their turn in.
constexpr const char* slot_queue_table = "unit-slot-queue";

// orders.factory-repeat marks, one byte per unit slot.

/// Turns a yard by quarter turns.
///
/// @param yard the yard, row by row, `width` cells a row
/// @param width footprint width in cells
/// @param depth footprint depth in cells
/// @param quarter_turns 1 (east), 2 (north) or 3 (west)
/// @param[out] turned as many cells as the yard: the turned yard, its rows
///        `depth` cells long for an odd number of quarter turns and `width`
///        long otherwise
void turn_yard(
    std::span<const uint8_t> yard,
    int32_t width,
    int32_t depth,
    uint8_t quarter_turns,
    std::span<uint8_t> turned
) {
    const bool odd = (quarter_turns & 1) != 0;
    const int32_t rows = odd ? width : depth;
    const int32_t row_length = odd ? depth : width;
    for (int32_t row = 0; row < rows; ++row)
        for (int32_t column = 0; column < row_length; ++column) {
            int32_t from_row = 0;
            int32_t from_column = 0;
            switch (quarter_turns) {
            case 1:
                from_row = column;
                from_column = width - row - 1;
                break;
            case 2:
                from_row = depth - row - 1;
                from_column = width - column - 1;
                break;
            default:
                from_row = depth - column - 1;
                from_column = row;
                break;
            }
            turned
                [static_cast<std::size_t>(row) * static_cast<std::size_t>(row_length) +
                 static_cast<std::size_t>(column)] = yard
                    [static_cast<std::size_t>(from_row) * static_cast<std::size_t>(width) +
                     static_cast<std::size_t>(from_column)];
        }
}

} // namespace

void Match::keep_carried_deaths() {
    bool named = false;
    for (std::size_t type = 0; type < unit_type_rule_count_ && !named; ++type)
        named = unit_type_rules_[type].transported_explode_as.size != 0 ||
                unit_type_rules_[type].transported_self_destruct_as.size != 0;
    if (!named)
        return;
    carried_deaths_ = std::make_unique<uint8_t[]>(slots_.size());
    const RuleStateTable table{
        "carried-deaths",
        this,
        [](void* context) -> std::span<const uint8_t> {
            const auto& match = *static_cast<Match*>(context);
            return {match.carried_deaths_.get(), match.slots_.size()};
        },
        [](void* context, std::span<const uint8_t> bytes) {
            auto& match = *static_cast<Match*>(context);
            if (bytes.size() != match.slots_.size())
                return false;
            std::memcpy(match.carried_deaths_.get(), bytes.data(), bytes.size());
            return true;
        }
    };
    if (!add_rule_state(rule_state_, table))
        fault_.note("the deaths of carried units cannot be kept");
}

void Match::keep_patrol_reclaim_shares() {
    const auto& rule = rules().orders.patrol_reclaim_thresholds;
    for (auto& shares : patrol_reclaim_shares_)
        shares = {
            static_cast<uint8_t>(rule.metal_percent), static_cast<uint8_t>(rule.energy_percent)
        };
    if (!rule.enabled)
        return;
    // Each machine holds the shares its own players chose.
    const RuleStateTable table{
        "patrol-reclaim-shares",
        this,
        [](void* context) -> std::span<const uint8_t> {
            const auto& shares = static_cast<Match*>(context)->patrol_reclaim_shares_;
            return {shares.front().data(), shares.size() * shares.front().size()};
        },
        [](void* context, std::span<const uint8_t> bytes) {
            auto& shares = static_cast<Match*>(context)->patrol_reclaim_shares_;
            if (bytes.size() != shares.size() * shares.front().size())
                return false;
            for (const uint8_t share : bytes)
                if (share > 100)
                    return false;
            std::memcpy(shares.front().data(), bytes.data(), bytes.size());
            return true;
        },
        false
    };
    if (!add_rule_state(rule_state_, table))
        fault_.note("the patrol reclaim shares cannot be kept");
}

int32_t Match::patrol_reclaim_percent(uint8_t player, bool metal) const noexcept {
    constexpr int32_t base_percent = 20;
    return player < patrol_reclaim_shares_.size() ? patrol_reclaim_shares_[player][metal ? 0 : 1]
                                                  : base_percent;
}

bool Match::set_patrol_reclaim_percent(uint8_t player, bool metal, int32_t percent) noexcept {
    if (!rules().orders.patrol_reclaim_thresholds.enabled ||
        player >= patrol_reclaim_shares_.size() || percent < 0 || percent > 100)
        return false;
    patrol_reclaim_shares_[player][metal ? 0 : 1] = static_cast<uint8_t>(percent);
    return true;
}

void Match::keep_share_threshold_percents() {
    if (!rules().sharing.percent_thresholds.enabled)
        return;
    // Each machine holds the percentages its own players chose.
    const RuleStateTable table{
        "share-percents",
        this,
        [](void* context) -> std::span<const uint8_t> {
            const auto& percents = static_cast<Match*>(context)->share_threshold_percents_;
            return {percents.front().data(), percents.size() * percents.front().size()};
        },
        [](void* context, std::span<const uint8_t> bytes) {
            auto& percents = static_cast<Match*>(context)->share_threshold_percents_;
            if (bytes.size() != percents.size() * percents.front().size())
                return false;
            for (const uint8_t kept : bytes)
                if (kept > 101)
                    return false;
            std::memcpy(percents.front().data(), bytes.data(), bytes.size());
            return true;
        },
        false
    };
    if (!add_rule_state(rule_state_, table))
        fault_.note("the share threshold percentages cannot be kept");
}

std::optional<int32_t> Match::share_threshold_percent(uint8_t player, bool metal) const noexcept {
    if (player >= share_threshold_percents_.size())
        return std::nullopt;
    const uint8_t kept = share_threshold_percents_[player][metal ? 0 : 1];
    return kept == 0 ? std::nullopt : std::optional<int32_t>{kept - 1};
}

bool Match::set_share_threshold_percent(
    uint8_t player, bool metal, std::optional<int32_t> percent
) noexcept {
    if (!rules().sharing.percent_thresholds.enabled || player >= share_threshold_percents_.size() ||
        (percent && (*percent < 0 || *percent > 100)))
        return false;
    share_threshold_percents_[player][metal ? 0 : 1] =
        percent ? static_cast<uint8_t>(*percent + 1) : uint8_t{0};
    follow_share_threshold_percents();
    return true;
}

void Match::follow_share_threshold_percents() noexcept {
    const auto part = [](float storage, uint8_t kept) {
        return storage > 0.0F ? storage * (static_cast<float>(kept - 1) / 100.0F) : 0.0F;
    };
    for (std::size_t slot = 0; slot < share_threshold_percents_.size(); ++slot) {
        const auto& kept = share_threshold_percents_[slot];
        auto& player = state().game.players[slot];
        if (kept[0] != 0)
            player.metal_share_threshold = part(player.metal_storage, kept[0]);
        if (kept[1] != 0)
            player.energy_share_threshold = part(player.energy_storage, kept[1]);
    }
}

void Match::keep_factory_repeat() {
    if (!rules().orders.factory_repeat.enabled)
        return;
    if (!factory_controls_.start(slots_.size(), rule_state_))
        fault_.note("factory repeat and pause cannot be kept");
}

bool Match::factory_repeating(uint16_t unit) const noexcept {
    return factory_controls_.repeating(unit);
}

bool Match::factory_paused(uint16_t unit) const noexcept {
    return factory_controls_.paused(unit);
}

bool Match::factory_kept_open(uint16_t unit) const noexcept {
    return factory_controls_.kept_open(unit);
}

bool Match::factory_controls_writable(uint16_t unit) const noexcept {
    if (!rules().orders.factory_repeat.enabled || !factory_controls_.on())
        return false;
    if (unit >= slots_.size() || slots_[unit].unit == nullptr)
        return false;
    const auto flags = slots_[unit].record.flags;
    if ((flags & OA_UNIT_FLAG_LIVE) == 0 || (flags & OA_UNIT_FLAG_DEATH_PENDING) != 0)
        return false;
    const auto owner = slots_[unit].record.owner_index;
    if (owner >= OA_PLAYER_COUNT)
        return false;
    return state().game.players[owner].status == OA_PLAYER_STATUS_LOCAL;
}

bool Match::set_factory_repeating(uint16_t unit, bool enabled) noexcept {
    if (!factory_controls_writable(unit))
        return false;
    factory_controls_.set_repeating(unit, enabled);
    return true;
}

bool Match::set_factory_paused(uint16_t unit, bool enabled) {
    if (!factory_controls_writable(unit))
        return false;
    factory_controls_.set_paused(unit, enabled);
    if (enabled) {
        wake_factory_production(unit);
        return true;
    }
    const auto* head = orders(unit).primary;
    const auto* record = head != nullptr ? runtime_order(head) : nullptr;
    if (head != nullptr && head->kind == building_build_kind && record != nullptr &&
        record->construction.remaining > 0) {
        wake_factory_production(unit);
        return true;
    }
    if (factory_controls_.kept_open(unit)) {
        set_activation(slots_[unit], /*mask*/ 1, false);
        factory_controls_.set_kept_open(unit, false);
    }
    return true;
}

void Match::clear_factory_controls(uint16_t unit) noexcept {
    factory_controls_.clear(unit);
}

void Match::note_factory_kept_open(uint16_t unit) noexcept {
    factory_controls_.set_kept_open(unit, true);
}

void Match::keep_unit_rules() {
    const auto& units = rules().units;
    auto& spawn_rules = state_.tables.rules;
    spawn_rules.start_submerged =
        units.water_state_rules.enabled && units.water_state_rules.start_submerged;
    spawn_rules.hardened_scripts = rules().scripts.hardened_interpreter.enabled;
    const auto& reuse = units.id_reuse_delay;
    if (reuse.enabled && (reuse.round_robin || reuse.ticks > 0)) {
        slot_reuse_word_count_ =
            reuse.round_robin ? sim::unit_spawn::place_queue_words(input_.per_player_limit)
                              : static_cast<std::size_t>(OA_PLAYER_COUNT) * input_.per_player_limit;
        slot_reuse_words_ = std::make_unique<int32_t[]>(slot_reuse_word_count_);
        const std::span<int32_t> words(slot_reuse_words_.get(), slot_reuse_word_count_);
        if (reuse.round_robin)
            spawn_rules.place_queue = words;
        else
            spawn_rules.reuse_ticks = words;
        spawn_rules.reuse_delay_ticks = reuse.ticks;
        const RuleStateTable table{
            reuse.round_robin ? slot_queue_table : slot_reuse_table,
            this,
            [](void* context) -> std::span<const uint8_t> {
                const auto& match = *static_cast<Match*>(context);
                return {
                    reinterpret_cast<const uint8_t*>(match.slot_reuse_words_.get()),
                    match.slot_reuse_word_count_ * sizeof(int32_t)
                };
            },
            [](void* context, std::span<const uint8_t> bytes) {
                auto& match = *static_cast<Match*>(context);
                if (bytes.size() != match.slot_reuse_word_count_ * sizeof(int32_t))
                    return false;
                std::memcpy(match.slot_reuse_words_.get(), bytes.data(), bytes.size());
                return true;
            }
        };
        if (!add_rule_state(rule_state_, table))
            fault_.note("the unit slot reuse state cannot be kept");
    }
    if (!units.build_rotation.enabled)
        return;
    constexpr uint8_t turned_facings = data::match_rules::build_facing::east |
                                       data::match_rules::build_facing::north |
                                       data::match_rules::build_facing::west;
    const auto view = rules_view();
    const auto turns = [&](std::size_t type) -> std::size_t {
        if (type == 0 || type >= input_.fields.size())
            return 0;
        const auto& runtime = world_.types[type];
        const int32_t width = runtime.footprint_x;
        const int32_t depth = runtime.footprint_z;
        const auto yard = input_.fields[type].yard_mask;
        if (runtime.bm_code != 0 || (view.unit_type(type).build_facings & turned_facings) == 0 ||
            width < 1 || depth < 1 || width > turned_footprint_limit ||
            depth > turned_footprint_limit ||
            yard.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(depth))
            return 0;
        return yard.size();
    };
    turned_yard_type_count_ = world_.types.size();
    turned_yard_starts_ = std::make_unique<uint32_t[]>(turned_yard_type_count_);
    std::size_t total = 0;
    for (std::size_t type = 0; type < turned_yard_type_count_; ++type)
        total += 3 * turns(type);
    turned_yard_cells_ = std::make_unique<uint8_t[]>(total);
    std::size_t next = 0;
    for (std::size_t type = 0; type < turned_yard_type_count_; ++type) {
        const auto cells = turns(type);
        if (cells == 0)
            continue;
        turned_yard_starts_[type] = static_cast<uint32_t>(next + 1);
        for (uint8_t facing = 1; facing < 4; ++facing) {
            turn_yard(
                input_.fields[type].yard_mask,
                world_.types[type].footprint_x,
                world_.types[type].footprint_z,
                facing,
                {turned_yard_cells_.get() + next, cells}
            );
            next += cells;
        }
    }
}

uint8_t Match::build_facing(uint16_t type, uint8_t facing) const noexcept {
    facing &= 3U;
    if (facing == 0 || type >= turned_yard_type_count_ || turned_yard_starts_[type] == 0)
        return 0;
    const auto facings = rules_view().unit_type(type).build_facings;
    return (facings & (1U << facing)) != 0 ? facing : uint8_t{0};
}

uint8_t Match::build_facings(uint16_t type) const noexcept {
    uint8_t facings = data::match_rules::build_facing::south;
    for (uint8_t facing = 1; facing < 4; ++facing)
        if (build_facing(type, facing) == facing)
            facings = static_cast<uint8_t>(facings | (1U << facing));
    return facings;
}

uint8_t Match::build_facing_of_heading(uint16_t type, uint16_t heading) const noexcept {
    const auto turned = static_cast<uint16_t>(heading + facing_heading_offset);
    return build_facing(type, static_cast<uint8_t>(turned >> facing_heading_shift));
}

uint8_t Match::unit_build_facing(const oa::Unit& unit) const noexcept {
    const auto type = unit.type_index;
    const auto facing = build_facing_of_heading(type, unit.heading);
    if (facing == 0)
        return 0;
    const auto& runtime = world_.types[type];
    const bool odd = (facing & 1U) != 0;
    const auto width = odd ? runtime.footprint_z : runtime.footprint_x;
    const auto depth = odd ? runtime.footprint_x : runtime.footprint_z;
    return unit.footprint_x == width && unit.footprint_z == depth ? facing : uint8_t{0};
}

std::span<const uint8_t> Match::turned_yard(uint16_t type, uint8_t facing) const noexcept {
    const auto cells = input_.fields[type].yard_mask.size();
    return {
        turned_yard_cells_.get() + (turned_yard_starts_[type] - 1U) + (facing - 1U) * cells, cells
    };
}

std::span<const uint8_t> Match::build_yard(uint16_t type, uint8_t facing) const noexcept {
    const auto turned = build_facing(type, facing);
    if (turned != 0)
        return turned_yard(type, turned);
    if (type >= input_.fields.size())
        return {};
    return input_.fields[type].yard_mask;
}

std::span<const uint8_t> Match::unit_yard(sim::unit_spawn::Slot& slot) const {
    if (turned_yard_type_count_ != 0 && slot.unit != nullptr)
        if (const auto facing = unit_build_facing(slot.record); facing != 0)
            return turned_yard(slot.record.type_index, facing);
    return fields(slot).yard_mask;
}

bool Match::own_mobile_unit(uint16_t unit, uint8_t player) const noexcept {
    if (player == no_site_units_player || unit >= movement_.size() || unit >= slots_.size())
        return false;
    return movement_[unit] != nullptr && slots_[unit].record.owner_index == player;
}

void Match::set_build_facing(sim::simulation_state::Order& order, uint8_t facing) {
    if (auto* entry = runtime_order(&order)) {
        entry->construction.facing = static_cast<uint8_t>(facing & 3U);
        return;
    }
    fault_.note("build facing set on an order the match does not own");
}

} // namespace oa::sim::match_runtime
