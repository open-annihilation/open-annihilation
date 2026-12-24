// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The complete bank, mission catalogue and saved match sections.

#include "oa/kingdoms/data/persist.hpp"

#include "oa/base/text.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <new>
#include <string_view>

namespace oa::kingdoms::data::persist {
namespace sb = oa::data::save_bank;

namespace {
/// Releases a loaded bank, including any accounts opened before a read failed.
void close_saved_game(sb::Bank* bank) {
    sb::bank_destroy(bank);
    delete bank;
}

/// Selects the unit's mana blob and reports whether it holds any data.
bool open_mana(sb::Bank& bank, uint16_t slot) {
    char name[sizeof "uffffacc"]{};
    std::snprintf(name, sizeof name, "u%04xacc", static_cast<unsigned>(slot));
    return sb::bank_open_blob_name(&bank, name);
}
} // namespace

SavedGame save_open_kingdoms_saved_game(const char* path, const sb::FileSource& files) {
    SavedGame game(new (std::nothrow) sb::Bank{}, close_saved_game);
    if (!game)
        return game;
    if (!files.read_file)
        not_implemented("read_file");
    if (!sb::bank_read_file(
            game.get(), path, savegame_description, nullptr, &files, nullptr, bank_layout
        ))
        game.reset();
    return game;
}

void save_write_unit_acc(sb::Bank& bank, const KingdomsUnit& unit) {
    open_mana(bank, unit.slot_index);
    sb::bank_blob_seek(&bank, 0);
    const float mana = unit.mana_current;
    uint8_t bytes[sizeof mana]{};
    oa::base::bytes::store_le32(bytes, std::bit_cast<uint32_t>(mana));
    sb::bank_blob_write(&bank, bytes, sizeof bytes);
}

void save_read_unit_acc(sb::Bank& bank, KingdomsUnit& unit) {
    if (!open_mana(bank, unit.slot_index))
        return;
    sb::bank_blob_seek(&bank, 0);
    const float mana = unit.mana_current;
    uint8_t bytes[sizeof mana]{};
    oa::base::bytes::store_le32(bytes, std::bit_cast<uint32_t>(mana));
    sb::bank_blob_read(&bank, bytes, sizeof bytes);
    unit.mana_current = std::bit_cast<float>(oa::base::bytes::load_le32(bytes));
}

void detail::rewind_motion(sb::Bank& bank, uint16_t slot) {
    char name[sizeof "uffffmob"]{};
    std::snprintf(name, sizeof name, "u%04xmob", static_cast<unsigned>(slot));
    sb::bank_open_blob_name(&bank, name);
    sb::bank_blob_seek(&bank, 0);
}

namespace {

/// Sets the fields of a new counted string without disturbing its padding.
KingdomsStringObject start_mission_text(KingdomsStringObject field, uint8_t lead) {
    field.lead = lead;
    field.characters = 0;
    field.length = 0;
    field.capacity = 0;
    return field;
}

/// Appends nonempty text with room up to the end of its last 32-byte group.
KingdomsStringObject
append_mission_text(SavedMissionText& text, KingdomsStringObject field, std::string_view value) {
    if (value.empty())
        return field;
    constexpr uint32_t overhead = 2; // share count and terminator
    constexpr uint32_t group_mask = 31;
    if (value.size() > UINT32_MAX - overhead)
        not_implemented("saved mission text length");
    const uint32_t length = static_cast<uint32_t>(value.size());
    const uint32_t rounded = length | group_mask;
    const uint32_t capacity = rounded > UINT32_MAX - overhead ? length : rounded;
    const uint32_t size = capacity + overhead;
    if (text.used > text.bytes.size() || size > text.bytes.size() - text.used ||
        size > UINT32_MAX - text.used)
        not_implemented("saved mission text storage");
    auto* block = text.bytes.data() + text.used;
    block[0] = 0;
    std::memcpy(block + 1, value.data(), length);
    block[1 + length] = 0;
    field.characters = text.first + text.used + 1;
    field.length = length;
    field.capacity = capacity;
    text.used += size;
    return field;
}

} // namespace

SavedMissionRecord& save_init_empty_blank_record(SavedMissionRecord& row, SavedMissionText& text) {
    row.filename = start_mission_text(row.filename, 0);
    row.filename = append_mission_text(text, row.filename, "Empty");
    row.label = start_mission_text(row.label, 0);
    row.label = append_mission_text(text, row.label, "Blank");
    row.campaign = start_mission_text(row.campaign, 0);
    row.mission = start_mission_text(row.mission, 0);
    return row;
}

SavedMissionRecord& save_read_campaign_mission(
    SavedMissionRecord& row,
    SavedMissionText& text,
    KingdomsStringObject filename,
    const char* player,
    const MissionSummaryHooks& hooks
) {
    constexpr uint8_t copy_threshold = 254;
    constexpr uint8_t private_text = 255;
    constexpr unsigned capacity_high_byte = 24;
    row.filename = start_mission_text(row.filename, filename.lead);
    uint8_t* shares = nullptr;
    const char* name = "";
    if (filename.characters) {
        const uint32_t start = filename.characters - text.first;
        if (!start || text.used > text.bytes.size() || start >= text.used ||
            filename.length >= text.used - start || text.bytes[start + filename.length])
            not_implemented("saved mission file name");
        shares = text.bytes.data() + start - 1;
        name = reinterpret_cast<const char*>(shares + 1);
        if (filename.length && *shares < copy_threshold) {
            row.filename.characters = filename.characters;
            row.filename.length = filename.length;
            row.filename.capacity = filename.capacity;
            ++*shares;
        } else {
            row.filename = append_mission_text(text, row.filename, {name, filename.length});
        }
    }
    const auto lead = static_cast<uint8_t>(filename.capacity >> capacity_high_byte);
    row.label = start_mission_text(row.label, lead);
    row.label = append_mission_text(text, row.label, "Blank");
    row.campaign = start_mission_text(row.campaign, lead);
    row.mission = start_mission_text(row.mission, lead);

    char path[256]{};
    std::snprintf(path, sizeof path, "SavedGames\\%s\\%s", player ? player : "", name);
    if (!hooks.open_summary)
        not_implemented("open_summary");
    if (auto summary = hooks.open_summary(hooks.context, path)) {
        if (const char* book = sb::bank_get_text(summary.get(), "Campaign", nullptr))
            row.campaign = append_mission_text(text, row.campaign, book);
        if (const char* mission = sb::bank_get_text(summary.get(), "Mission", nullptr))
            row.mission = append_mission_text(text, row.mission, mission);
    }
    if (shares && *shares && *shares != private_text)
        --*shares;
    return row;
}

namespace {

constexpr uint8_t custom_scoring = 4;
constexpr int32_t individual_mission = 1;
constexpr int32_t named_mission = 2;
constexpr uint8_t named_controller = 2;
constexpr int32_t default_team = 4;
constexpr float initial_pool_cap = 1.0f;
constexpr uint32_t clock_bytes =
    offsetof(KingdomsGame, mission_end) - offsetof(KingdomsGame, last_clock);
static_assert(clock_bytes == 32);

/// Opens the account for a numbered seat, returning whether it already existed.
bool open_player_account(sb::Bank& bank, int seat) {
    char name[sizeof("Player9")];
    std::snprintf(name, sizeof name, "Player%d", seat);
    return sb::bank_open_account(&bank, name);
}

/// Finds the first side with the stored name, ignoring ASCII letter case.
uint8_t find_saved_side(const KingdomsGame& game, const char* name) {
    if (name == nullptr)
        return 0;
    const int32_t side_count = game.side_count;
    const int32_t count = std::min<int32_t>(side_count, OA_KINGDOMS_SIDE_SLOT_COUNT);
    for (int32_t index = 0; index < count; ++index) {
        const auto& side = game.sides[index].name;
        const std::string_view text(side, std::find(std::begin(side), std::end(side), '\0'));
        if (base::text::iequals(text, name))
            return static_cast<uint8_t>(index);
    }
    return 0;
}

/// Resolves the mission's rules for player names and teams.
int32_t score_mission_kind(const KingdomsGame& game, const PlayerScoreHooks& hooks) {
    if (!hooks.mission_kind)
        not_implemented("mission_kind");
    return hooks.mission_kind(hooks.context, game.mission);
}

} // namespace

void save_read_player_scores(KingdomsGame& game, sb::Bank& bank, const PlayerScoreHooks& hooks) {
    sb::bank_open_account(&bank, "Players");
    game.local_seat =
        static_cast<uint8_t>(sb::bank_get_int(&bank, "Human Player", OA_KINGDOMS_PLAYER_COUNT));
    game.periodic_seat = game.local_seat;
    const bool custom = (sb::bank_get_int(&bank, "Custom Scoring", 0) & 1) != 0;
    game.send_enable =
        static_cast<uint8_t>((game.send_enable & ~custom_scoring) | (custom ? custom_scoring : 0));
    sb::bank_open_blob_name(&bank, "GameTime");
    auto clock = std::as_writable_bytes(std::span(&game, 1))
                     .subspan<offsetof(KingdomsGame, last_clock), clock_bytes>();
    sb::bank_blob_read(&bank, clock.data(), clock_bytes);
    game.pause_bit = static_cast<uint16_t>(game.pause_bit & ~OA_KINGDOMS_PAUSE_BIT);

    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        auto& player = game.players[seat];
        if (!open_player_account(bank, seat)) {
            player.status = 0;
            continue;
        }
        player.kills = static_cast<uint16_t>(sb::bank_get_int(&bank, "Kills", 0));
        player.losses = static_cast<uint16_t>(sb::bank_get_int(&bank, "Losses", 0));
        player.score = static_cast<uint32_t>(sb::bank_get_int(&bank, "Score", 0));
        player.schedule_tick = static_cast<uint32_t>(sb::bank_get_int(&bank, "UpdateTime", 0));
        player.win_lose_tick = static_cast<uint32_t>(sb::bank_get_int(&bank, "WinLoseTime", 0));
        const char* side = sb::bank_get_text(&bank, "Side", nullptr);
        if (!hooks.info)
            not_implemented("score_info");
        auto& info = hooks.info(hooks.context, player.player_info);
        info.side = find_saved_side(game, side);
        info.colour = static_cast<uint8_t>(sb::bank_get_int(&bank, "Logo", 0));
        if (!hooks.pool)
            not_implemented("score_pool");
        auto& pool = hooks.pool(hooks.context, player.float_object);
        pool.level = static_cast<float>(sb::bank_get_real(&bank, "Mogrium", 0));
        pool.gate = static_cast<float>(sb::bank_get_real(&bank, "MogriumSpecialLimit", 0));
        pool.total = sb::bank_get_real(&bank, "MogriumProduced", 0);
        pool.wasted = sb::bank_get_real(&bank, "MogriumWasted", 0);
        if (pool.level > initial_pool_cap)
            pool.cap = pool.level;

        sb::bank_open_blob_name(&bank, "Alliances");
        if (sb::bank_blob_size(&bank) == OA_KINGDOMS_PLAYER_RECORD_COUNT)
            sb::bank_blob_read(&bank, player.allied, sizeof player.allied);
        player.allied[seat] = 1;
        const auto sharing = static_cast<uint32_t>(sb::bank_get_int(&bank, "AutoShareMana", 0));
        for (size_t other = 0; other < std::size(player.share_with); ++other)
            player.share_with[other] = (sharing >> other) & 1u;
        if (score_mission_kind(game, hooks) != individual_mission) {
            if (!hooks.set_team)
                not_implemented("set_team");
            hooks.set_team(
                hooks.context,
                player,
                static_cast<uint8_t>(sb::bank_get_int(&bank, "Team", default_team))
            );
        }
    }
}

void save_write_player_scores(
    const KingdomsGame& game, sb::Bank& bank, const PlayerScoreHooks& hooks
) {
    sb::bank_open_account(&bank, "Players");
    sb::bank_set_int(&bank, "Human Player", game.local_seat);
    sb::bank_set_int(&bank, "Custom Scoring", (game.send_enable & custom_scoring) != 0);
    sb::bank_open_blob_name(&bank, "GameTime");
    const auto clock = std::as_bytes(std::span(&game, 1))
                           .subspan<offsetof(KingdomsGame, last_clock), clock_bytes>();
    sb::bank_blob_write(&bank, clock.data(), clock_bytes);

    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const auto& player = game.players[seat];
        if (!player.status)
            continue;
        open_player_account(bank, seat);
        sb::bank_set_int(&bank, "Kills", static_cast<int16_t>(player.kills));
        sb::bank_set_int(&bank, "Losses", static_cast<int16_t>(player.losses));
        sb::bank_set_int(&bank, "Score", static_cast<int32_t>(player.score));
        sb::bank_set_int(&bank, "UpdateTime", static_cast<int32_t>(player.schedule_tick));
        sb::bank_set_int(&bank, "WinLoseTime", static_cast<int32_t>(player.win_lose_tick));
        sb::bank_set_int(&bank, "Controller", player.status);
        if (score_mission_kind(game, hooks) == named_mission && player.status == named_controller)
            sb::bank_set_text(&bank, "Name", player.name);
        if (!hooks.info)
            not_implemented("score_info");
        const auto& info = hooks.info(hooks.context, player.player_info);
        sb::bank_set_int(&bank, "Logo", info.colour);
        if (info.side >= OA_KINGDOMS_SIDE_SLOT_COUNT)
            not_implemented("score_side");
        sb::bank_set_text(&bank, "Side", game.sides[info.side].name);
        if (!hooks.pool)
            not_implemented("score_pool");
        const auto& pool = hooks.pool(hooks.context, player.float_object);
        sb::bank_set_real(&bank, "Mogrium", pool.level);
        sb::bank_set_real(&bank, "MogriumSpecialLimit", pool.gate);
        sb::bank_set_real(&bank, "MogriumProduced", pool.total);
        sb::bank_set_real(&bank, "MogriumWasted", pool.wasted);
        sb::bank_open_blob_name(&bank, "Alliances");
        sb::bank_blob_write(&bank, player.allied, sizeof player.allied);
        // Keep the alliance blob unchanged. Each set bit names a mana recipient.
        int32_t sharing = 0;
        for (size_t other = 0; other < std::size(player.share_with); ++other)
            if (player.share_with[other])
                sharing |= 1 << other;
        if (sharing || sb::bank_get_int(&bank, "AutoShareMana", 0))
            sb::bank_set_int(&bank, "AutoShareMana", sharing);
        if (score_mission_kind(game, hooks) != individual_mission) {
            if (!hooks.team)
                not_implemented("team");
            sb::bank_set_int(&bank, "Team", hooks.team(hooks.context, player));
        }
    }
}

namespace {

constexpr int32_t saved_unit_version = 44;
constexpr uint32_t short_unit_bytes = 233;

/// Requires a simulation call only on the path that reaches it.
template <class Call>
Call unit_save_call(Call call, const char* name) {
    if (!call)
        not_implemented(name);
    return call;
}

/// Returns the saved slot of a live link, zero for no link or a dead unit.
uint16_t saved_link(const UnitSaveHooks& hooks, oa_ref32 link, SavedLink kind) {
    if (!link)
        return 0;
    const auto& unit = unit_save_call(hooks.linked_unit, "linked_unit")(hooks.context, link, kind);
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) ? unit.slot_index : 0;
}

/// Preserves the four script bits and three disjoint groups of unit flags.
uint32_t saved_unit_flags(const KingdomsUnit& unit) {
    constexpr uint32_t script_mask = 0xf;
    constexpr uint32_t low_mask = 0x3ff;
    constexpr uint32_t middle_bit = 0x800;
    constexpr uint32_t high_mask = 0x3ff000;
    return (unit.script_bits & script_mask) | ((unit.flags & low_mask) << 4) |
           ((unit.flags & middle_bit) << 3) | ((unit.flags & high_mask) << 6);
}

/// Combines the high unit bits, squad formation, and low four trailing bits.
uint32_t
saved_extra_flags(const KingdomsUnit& unit, uint32_t formation, const UnitSaveHooks& hooks) {
    constexpr uint32_t tail_mask = 0xf;
    constexpr uint32_t formation_bit = 1;
    constexpr uint32_t silhouette_bit = 2;
    uint32_t flags = (unit.flags >> 28) | ((formation & formation_bit) << 4) |
                     ((unit.flag_tail & tail_mask) << 5);
    if ((unit.flags & OA_KINGDOMS_UNIT_DYING) && unit.script_machine &&
        unit_save_call(hooks.model, "model")(hooks.context, unit.script_machine).silhouette)
        flags |= silhouette_bit;
    return flags;
}

/// Writes one numbered unit's data after its script, orders, motion and mana.
void fill_saved_unit(
    SavedUnit& saved, const KingdomsUnit& unit, uint32_t order_count, const UnitSaveHooks& hooks
) {
    using oa::base::bytes::store_le16;
    using oa::base::bytes::store_le32;
    const auto& def = unit_save_call(hooks.definition, "definition")(hooks.context, unit.def);
    for (size_t i = 0; i < sizeof saved.unitname; ++i) {
        saved.unitname[i] = def.unitname[i];
        if (!saved.unitname[i])
            break;
    }
    saved.seat = unit.seat_byte;
    store_le16(saved.slot, unit.slot_index);
    store_le32(saved.order_count, order_count);
    store_le32(saved.has_motion, unit.motion != 0);
    store_le32(saved.pos_x, static_cast<uint32_t>(unit.pos_x));
    store_le32(saved.pos_y, static_cast<uint32_t>(unit.pos_y));
    store_le32(saved.pos_z, static_cast<uint32_t>(unit.pos_z));
    store_le16(saved.bank, unit.bank);
    store_le16(saved.heading, unit.heading);
    store_le16(saved.pitch, unit.pitch);
    store_le16(saved.health, static_cast<uint16_t>(unit.health));
    store_le16(saved.kill_count, unit.kill_count);
    store_le32(saved.experience, static_cast<uint32_t>(unit.experience));
    const float level = unit.level_override;
    store_le32(saved.level_override, std::bit_cast<uint32_t>(level));

    const uint16_t carrier = saved_link(hooks, unit.carrier, SavedLink::carrier);
    store_le16(saved.carrier, carrier);
    saved.attach_piece = carrier ? unit.attach_piece : -1;
    store_le16(saved.credit_unit, saved_link(hooks, unit.credit_unit, SavedLink::credit));
    for (int32_t i = 0; i < static_cast<int32_t>(std::size(saved.squad_values)); ++i) {
        const int32_t value = unit_save_call(hooks.squad_value, "sim_squad_dword")(
            hooks.context, unit.seat, static_cast<int32_t>(unit.squad_index), i
        );
        store_le32(saved.squad_values[i], static_cast<uint32_t>(value));
    }
    saved.credit_seat = unit.credit_seat;
    store_le16(saved.cell_x, static_cast<uint16_t>(unit.cell[0]));
    store_le16(saved.cell_z, static_cast<uint16_t>(unit.cell[1]));
    store_le16(saved.footprint_x, static_cast<uint16_t>(unit.footprint_x));
    store_le16(saved.footprint_z, static_cast<uint16_t>(unit.footprint_z));
    store_le32(saved.squad_index, unit.squad_index);
    const int32_t formation = unit_save_call(hooks.formation, "sim_squad_field")(
        hooks.context, unit.seat, static_cast<int32_t>(unit.squad_index)
    );
    const float remaining = unit.build_remaining;
    store_le32(saved.build_remaining, std::bit_cast<uint32_t>(remaining));
    saved.credit_state = unit.credit_state;
    saved.place_mark_a = unit.place_mark_a;
    saved.place_mark_b = unit.place_mark_b;
    store_le32(saved.dirty_bits, unit.dirty_bits);
    saved.attach_extra = unit.attach_extra;
    store_le16(saved.activity, unit.activity);
    store_le32(saved.callback_cleared, unit.callback_cleared);
    store_le32(saved.flags, saved_unit_flags(unit));
    store_le32(saved.extra_flags, saved_extra_flags(unit, static_cast<uint32_t>(formation), hooks));
    const float attack = unit.attack_scale;
    const float armor = unit.armor_scale;
    store_le32(saved.attack_scale, std::bit_cast<uint32_t>(attack));
    store_le32(saved.armor_scale, std::bit_cast<uint32_t>(armor));
    saved.step_code = unit.step_code;
    saved.track_count = unit.track_count;
    store_le32(saved.trigger_bits, unit.trigger_bits);
    saved.activity_gate = unit.activity_gate;
    store_le32(saved.speed_limit, static_cast<uint32_t>(unit.speed_limit));
    for (int i = 0; i < static_cast<int>(std::size(saved.track_unit)); ++i)
        store_le16(saved.track_unit[i], i < saved.track_count ? unit.track_unit[i] : 0);
    store_le16(saved.saved_cell_x, unit.saved_cell_x);
    store_le16(saved.saved_cell_z, unit.saved_cell_z);
    saved.stage = unit.stage;
    constexpr uint16_t saved_slot_mask = 7;
    for (size_t i = 0; i < std::size(saved.weapons); ++i) {
        const auto& slot = unit.weapons[i];
        auto& out = saved.weapons[i];
        store_le32(
            out.reload_state,
            unit_save_call(hooks.reload_state, "reload_state")(hooks.context, slot)
        );
        store_le16(out.switch_reload, slot.switch_reload);
        store_le16(out.aim_a, slot.aim_a);
        store_le16(out.aim_b, slot.aim_b);
        out.flags = static_cast<uint8_t>(slot.flags & saved_slot_mask);
    }
}

} // namespace

void save_read_units(sb::Bank& bank, const UnitSaveHooks& hooks) {
    if (!sb::bank_open_account(&bank, "Units") ||
        sb::bank_get_int(&bank, "Version", 0) != saved_unit_version)
        return;
    const int32_t count = sb::bank_get_int(&bank, "Number of Units", 0);
    for (int32_t index = 0; index < count; ++index) {
        if (!sb::bank_open_blob_id(&bank, index))
            continue;
        sb::bank_blob_seek(&bank, 0);
        SavedUnit saved{};
        const uint32_t size = sb::bank_blob_read(&bank, &saved, sizeof saved);
        if (size != sizeof saved && size != short_unit_bytes)
            continue;
        const uint16_t slot = size == short_unit_bytes ? 0 : oa::base::bytes::load_le16(saved.slot);
        unit_save_call(hooks.restore, "sim_eval_unit_expr")(hooks.context, slot, bank);
    }
}

void save_write_units(
    sb::Bank& bank,
    const KingdomsGame& game,
    std::span<const KingdomsUnit> units,
    const UnitSaveHooks& hooks
) {
    sb::bank_open_account(&bank, "Units");
    const oa_ref32 last = game.unit_array_end;
    const oa_ref32 first = game.unit_array_begin;
    if (first > last)
        return;
    const size_t length = (last - first) / sizeof(KingdomsUnit) + 1;
    if (length > units.size()) {
        std::fputs("unit range exceeds its storage\n", stderr);
        std::abort();
    }
    SavedUnit saved{};
    int32_t count = 0;
    for (const auto& unit : units.first(length)) {
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
            continue;
        char name[32]{};
        std::snprintf(name, sizeof name, "Script%i", count);
        sb::bank_open_blob_name(&bank, name);
        unit_save_call(hooks.write_script, "write_script")(hooks.context, unit.script, bank);
        uint32_t orders = 0;
        for (oa_ref32 order : {unit.node_list, unit.flagged_node_list}) {
            while (order) {
                std::snprintf(
                    name, sizeof name, "u%04xm%04x", static_cast<unsigned>(unit.slot_index), orders
                );
                order = unit_save_call(hooks.write_order, "sim_lookup_build_script")(
                    hooks.context, order, unit, bank, name
                );
                ++orders;
            }
        }
        if (unit.motion)
            unit_save_call(hooks.write_mobility, "save_write_unit_mobility")(
                hooks.context, bank, unit
            );
        save_write_unit_acc(bank, unit);
        fill_saved_unit(saved, unit, orders, hooks);
        sb::bank_open_blob_id(&bank, count);
        sb::bank_blob_write(&bank, &saved, sizeof saved);
        ++count;
    }
    if (count > 0) {
        sb::bank_set_int(&bank, "Number of Units", count);
        sb::bank_set_int(&bank, "Version", saved_unit_version);
    }
}

} // namespace oa::kingdoms::data::persist
