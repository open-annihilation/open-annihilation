// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The complete bank, mission catalogue and saved match sections.

#include "oa/kingdoms/data/persist.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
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
    const auto lower = [](char ch) { return ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch; };
    const int32_t side_count = game.side_count;
    const int32_t count = std::min<int32_t>(side_count, OA_KINGDOMS_SIDE_SLOT_COUNT);
    for (int32_t index = 0; index < count; ++index) {
        const auto& side = game.sides[index].name;
        const std::string_view text(side, std::find(std::begin(side), std::end(side), '\0'));
        if (std::ranges::equal(text, std::string_view(name), std::equal_to<>{}, lower, lower))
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
        player.pos_a = static_cast<uint16_t>(sb::bank_get_int(&bank, "Kills", 0));
        player.pos_b = static_cast<uint16_t>(sb::bank_get_int(&bank, "Losses", 0));
        player.pos_c = static_cast<uint32_t>(sb::bank_get_int(&bank, "Score", 0));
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
        sb::bank_set_int(&bank, "Kills", static_cast<int16_t>(player.pos_a));
        sb::bank_set_int(&bank, "Losses", static_cast<int16_t>(player.pos_b));
        sb::bank_set_int(&bank, "Score", static_cast<int32_t>(player.pos_c));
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

namespace {

int32_t signed_word(uint32_t value) {
    return std::bit_cast<int32_t>(value);
}

uint32_t unsigned_word(int32_t value) {
    return std::bit_cast<uint32_t>(value);
}

/// Keeps the links a fresh placement allocated. Every other word comes from
/// the saved unit so the next tick sees the same scalars.
void overlay_unit(KingdomsUnit& live, const KingdomsUnit& image) {
    KingdomsUnit links{};
    std::memcpy(&links, &live, sizeof links);
    std::memcpy(&live, &image, sizeof live);
    live.heap_block = links.heap_block;
    live.motion = links.motion;
    live.node_list = links.node_list;
    live.flagged_node_list = links.flagged_node_list;
    live.script = links.script;
    live.script_machine = links.script_machine;
    live.callback_list = links.callback_list;
    for (size_t slot = 0; slot < std::size(live.weapons); ++slot)
        live.weapons[slot].weapon = links.weapons[slot].weapon;
}

/// Seat tables are allocated again for the new match. Their presence is what
/// a later tick walks; the saved scalars replace the rest of the record.
void overlay_player(KingdomsPlayer& live, const KingdomsPlayer& image) {
    KingdomsPlayer links{};
    std::memcpy(&links, &live, sizeof links);
    std::memcpy(&live, &image, sizeof live);
    live.player_info = links.player_info;
    live.squad_group = links.squad_group;
    live.squads = links.squads;
    live.los_bytes = links.los_bytes;
}

bool same_account(const char* left, const char* right) {
    if (left == nullptr || right == nullptr)
        return false;
    while (*left != 0 && *right != 0) {
        unsigned char a = static_cast<unsigned char>(*left++);
        unsigned char b = static_cast<unsigned char>(*right++);
        if (a >= 'A' && a <= 'Z')
            a = static_cast<unsigned char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = static_cast<unsigned char>(b - 'A' + 'a');
        if (a != b)
            return false;
    }
    return *left == *right;
}

bool resume_account_present(const sb::Bank& bank) {
    const auto* table = bank.accounts;
    if (table == nullptr)
        return false;
    for (int32_t i = 0; i < table->count; ++i) {
        if (same_account(table->items[i].name, "Resume"))
            return true;
    }
    return false;
}

constexpr int32_t resume_account_version = 1;

bool blob_size_is(sb::Bank& bank, const char* name, int32_t expect) {
    if (!sb::bank_open_blob_name(&bank, name))
        return expect == 0;
    return sb::bank_blob_size(&bank) == expect;
}

} // namespace

bool resume_layout_matches(sb::Bank& bank) {
    if (!resume_account_present(bank))
        return true;
    if (!sb::bank_open_account(&bank, "Resume"))
        return false;
    const auto version = sb::bank_get_int(&bank, "Version", -1);
    const auto player_bytes = sb::bank_get_int(&bank, "PlayerBytes", -1);
    const auto pool_bytes = sb::bank_get_int(&bank, "PoolBytes", -1);
    const auto shot_bytes = sb::bank_get_int(&bank, "ShotBytes", -1);
    const auto unit_bytes = sb::bank_get_int(&bank, "UnitBytes", -1);
    if (version != resume_account_version ||
        player_bytes != static_cast<int32_t>(sizeof(KingdomsPlayer)) ||
        pool_bytes != static_cast<int32_t>(sizeof(KingdomsPlayerPool)) ||
        shot_bytes != static_cast<int32_t>(sizeof(KingdomsShot)) ||
        unit_bytes != static_cast<int32_t>(sizeof(KingdomsUnit)))
        return false;

    const auto players =
        static_cast<int32_t>(sizeof(KingdomsPlayer) * OA_KINGDOMS_PLAYER_RECORD_COUNT);
    const auto pools = static_cast<int32_t>(sizeof(KingdomsPlayerPool) * OA_KINGDOMS_PLAYER_COUNT);
    if (!blob_size_is(bank, "Players", players) || !blob_size_is(bank, "Pools", pools))
        return false;

    const auto stored = sb::bank_get_int(&bank, "ShotCount", -1);
    if (stored < 0)
        return false;
    const auto shot_span =
        static_cast<int64_t>(stored) * static_cast<int64_t>(sizeof(KingdomsShot));
    if (shot_span > INT32_MAX || !blob_size_is(bank, "Shots", static_cast<int32_t>(shot_span)))
        return false;

    if (!sb::bank_open_blob_name(&bank, "Units"))
        return false;
    const auto unit_blob = sb::bank_blob_size(&bank);
    if (unit_blob < static_cast<int32_t>(sizeof(uint32_t)))
        return false;
    sb::bank_blob_seek(&bank, 0);
    uint32_t alive = 0;
    if (sb::bank_blob_read(&bank, &alive, sizeof alive) != sizeof alive)
        return false;
    constexpr uint32_t unit_cap = 100000;
    const auto each = sizeof(uint32_t) + sizeof(KingdomsUnit);
    const auto expect = sizeof(uint32_t) + static_cast<uint64_t>(alive) * each;
    return alive <= unit_cap && expect == static_cast<uint64_t>(unit_blob);
}

void save_write_resume_state(
    sb::Bank& bank,
    const KingdomsGame& game,
    uint32_t generator,
    uint32_t runtime_seed,
    uint32_t impact_seed,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsPlayerPool> pools,
    std::span<const KingdomsShot> shots
) {
    sb::bank_open_account(&bank, "Resume");
    sb::bank_set_int(&bank, "Version", resume_account_version);
    sb::bank_set_int(&bank, "PlayerBytes", static_cast<int32_t>(sizeof(KingdomsPlayer)));
    sb::bank_set_int(&bank, "PoolBytes", static_cast<int32_t>(sizeof(KingdomsPlayerPool)));
    sb::bank_set_int(&bank, "ShotBytes", static_cast<int32_t>(sizeof(KingdomsShot)));
    sb::bank_set_int(&bank, "UnitBytes", static_cast<int32_t>(sizeof(KingdomsUnit)));
    sb::bank_set_int(&bank, "Generator", signed_word(generator));
    sb::bank_set_int(&bank, "RuntimeSeed", signed_word(runtime_seed));
    sb::bank_set_int(&bank, "ImpactSeed", signed_word(impact_seed));
    sb::bank_set_int(&bank, "WindNext", signed_word(game.wind_next));
    sb::bank_set_int(&bank, "WindX", game.wind_x);
    sb::bank_set_int(&bank, "WindY", game.wind_y);
    sb::bank_set_int(&bank, "WindSpeed", game.wind_speed);
    sb::bank_set_int(&bank, "WindDir", game.wind_dir);
    sb::bank_set_int(&bank, "WindChanged", game.wind_changed);
    sb::bank_set_int(&bank, "ShotCount", static_cast<int32_t>(shots.size()));

    sb::bank_open_blob_name(&bank, "Players");
    sb::bank_blob_seek(&bank, 0);
    sb::bank_blob_write(&bank, game.players, sizeof game.players);
    sb::bank_open_blob_name(&bank, "Pools");
    sb::bank_blob_seek(&bank, 0);
    if (!pools.empty())
        sb::bank_blob_write(&bank, pools.data(), static_cast<uint32_t>(pools.size_bytes()));
    sb::bank_open_blob_name(&bank, "Shots");
    sb::bank_blob_seek(&bank, 0);
    if (!shots.empty())
        sb::bank_blob_write(&bank, shots.data(), static_cast<uint32_t>(shots.size_bytes()));

    uint32_t alive = 0;
    for (const auto& unit : units)
        alive += (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
    sb::bank_open_blob_name(&bank, "Units");
    sb::bank_blob_seek(&bank, 0);
    sb::bank_blob_write(&bank, &alive, sizeof alive);
    for (uint32_t slot = 0; slot < units.size(); ++slot) {
        if ((units[slot].flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
            continue;
        sb::bank_blob_write(&bank, &slot, sizeof slot);
        sb::bank_blob_write(&bank, &units[slot], sizeof(KingdomsUnit));
    }
}

bool save_read_resume_state(
    sb::Bank& bank,
    KingdomsGame& game,
    uint32_t& generator,
    uint32_t& runtime_seed,
    uint32_t& impact_seed,
    std::span<KingdomsUnit> units,
    std::span<KingdomsPlayerPool> pools,
    std::span<KingdomsShot> shots,
    int32_t& shot_count,
    bool* refused
) {
    if (!resume_layout_matches(bank)) {
        if (refused != nullptr)
            *refused = true;
        return false;
    }
    if (!sb::bank_open_account(&bank, "Resume"))
        return false;

    const auto next_generator =
        unsigned_word(sb::bank_get_int(&bank, "Generator", signed_word(generator)));
    const auto next_runtime =
        unsigned_word(sb::bank_get_int(&bank, "RuntimeSeed", signed_word(runtime_seed)));
    const auto next_impact =
        unsigned_word(sb::bank_get_int(&bank, "ImpactSeed", signed_word(impact_seed)));
    const auto wind_next =
        unsigned_word(sb::bank_get_int(&bank, "WindNext", signed_word(game.wind_next)));
    const auto wind_x = sb::bank_get_int(&bank, "WindX", game.wind_x);
    const auto wind_y = sb::bank_get_int(&bank, "WindY", game.wind_y);
    const auto wind_speed = sb::bank_get_int(&bank, "WindSpeed", game.wind_speed);
    const auto wind_dir = static_cast<int16_t>(sb::bank_get_int(&bank, "WindDir", game.wind_dir));
    const auto wind_changed =
        static_cast<uint16_t>(sb::bank_get_int(&bank, "WindChanged", game.wind_changed));

    KingdomsPlayer players[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    sb::bank_open_blob_name(&bank, "Players");
    sb::bank_blob_seek(&bank, 0);
    if (sb::bank_blob_read(&bank, players, sizeof players) != sizeof players) {
        if (refused != nullptr)
            *refused = true;
        return false;
    }

    const auto refuse = [&] {
        if (refused != nullptr)
            *refused = true;
        return false;
    };
    if (pools.size() != OA_KINGDOMS_PLAYER_COUNT)
        return refuse();
    KingdomsPlayerPool pool_image[OA_KINGDOMS_PLAYER_COUNT]{};
    sb::bank_open_blob_name(&bank, "Pools");
    sb::bank_blob_seek(&bank, 0);
    if (sb::bank_blob_read(&bank, pool_image, sizeof pool_image) != sizeof pool_image)
        return refuse();

    const int32_t stored = sb::bank_get_int(&bank, "ShotCount", -1);
    if (stored < 0 || stored > static_cast<int32_t>(shots.size()) ||
        stored > OA_KINGDOMS_SHOT_CAPACITY)
        return refuse();
    KingdomsShot shot_image[OA_KINGDOMS_SHOT_CAPACITY]{};
    if (stored > 0) {
        sb::bank_open_blob_name(&bank, "Shots");
        sb::bank_blob_seek(&bank, 0);
        const auto bytes =
            static_cast<uint32_t>(stored) * static_cast<uint32_t>(sizeof(KingdomsShot));
        if (sb::bank_blob_read(&bank, shot_image, bytes) != bytes)
            return refuse();
    }

    // The unit blob is walked once to reject a short record or a slot this
    // match cannot hold, and again only after every other blob has been read.
    auto read_units = [&](bool apply) {
        sb::bank_open_blob_name(&bank, "Units");
        sb::bank_blob_seek(&bank, 0);
        uint32_t alive = 0;
        if (sb::bank_blob_read(&bank, &alive, sizeof alive) != sizeof alive)
            return false;
        for (uint32_t index = 0; index < alive; ++index) {
            uint32_t slot = 0;
            KingdomsUnit image{};
            if (sb::bank_blob_read(&bank, &slot, sizeof slot) != sizeof slot ||
                sb::bank_blob_read(&bank, &image, sizeof image) != sizeof image ||
                slot >= units.size())
                return false;
            if (apply)
                overlay_unit(units[slot], image);
        }
        return true;
    };
    if (!read_units(false))
        return refuse();

    generator = next_generator;
    runtime_seed = next_runtime;
    impact_seed = next_impact;
    game.wind_next = wind_next;
    game.wind_x = wind_x;
    game.wind_y = wind_y;
    game.wind_speed = wind_speed;
    game.wind_dir = wind_dir;
    game.wind_changed = wind_changed;
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_RECORD_COUNT; ++seat)
        overlay_player(game.players[seat], players[seat]);
    std::memcpy(pools.data(), pool_image, sizeof pool_image);
    shot_count = stored;
    if (stored > 0) {
        std::memcpy(shots.data(), shot_image, static_cast<size_t>(stored) * sizeof(KingdomsShot));
    }
    if (!read_units(true))
        return refuse();
    return true;
}

} // namespace oa::kingdoms::data::persist
