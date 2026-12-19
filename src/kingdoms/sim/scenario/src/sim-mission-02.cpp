// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map script, its triggers, and the mission-script commands.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/rand15.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_reach.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace oa::kingdoms::sim::scenario {
namespace {

using map_script::CommandWords;
using map_script::MapScript;
using map_script::MapScriptHooks;
using oa::data::save_bank::Bank;
using map_script::ScriptValue;
using map_script::TriggerRect;
using map::CellPoint;
using map_script::mission_skip;
using map_script::trigger_slot_count;

/// Inset from the map edge before a random multiplayer start is drawn.
constexpr uint32_t start_inset = 0xa0;

/// Added to a random start draw before it is shifted into 16.16.
constexpr uint32_t start_margin = 0x50;

/// Multiplayer finish arguments.
constexpr int32_t finish_first = 6;
constexpr int32_t finish_second = 3;

/// Characters in the SetMission command word.
constexpr int32_t set_mission_length = 10;

/// Argument count SetAttribute and Attack require, and the word count
/// SetAttribute requires.
constexpr int32_t attribute_count = 2;

/// Sound volume of a mission cue.
constexpr int32_t cue_volume = 0x7f;

/// Hundredth, the scale of a percentage.
constexpr float hundredth = std::bit_cast<float>(0x3c23d70au);

/// Mission-script value name.
constexpr const char* value_name = "Mission Scripts";

const char empty_text[] = "";

template <typename Function>
Function require(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

[[nodiscard]] int32_t half_bits(float value) noexcept {
    return std::bit_cast<int32_t>(value) / 2;
}

[[nodiscard]] int32_t high_half(int32_t value) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(value) >> 16);
}

[[nodiscard]] uint32_t pack_cells(int16_t low, int16_t high) noexcept {
    return static_cast<uint16_t>(low) | (static_cast<uint32_t>(static_cast<uint16_t>(high)) << 16);
}

[[nodiscard]] bool build_finished(float value) noexcept {
    const uint32_t magnitude = std::bit_cast<uint32_t>(value) & 0x7fffffffu;
    return magnitude == 0u || magnitude > 0x7f800000u;
}

[[nodiscard]] unsigned char fold_letter(unsigned char value) noexcept {
    const unsigned char lowered = static_cast<unsigned char>(value - 0x41u);
    if (lowered < 0x1au)
        return static_cast<unsigned char>(value + 0x20u);
    return value;
}

[[nodiscard]] bool same_text(const char* left, const char* right) {
    if (left == nullptr || right == nullptr)
        not_implemented("command text");
    for (;;) {
        const unsigned char a = fold_letter(static_cast<unsigned char>(*left++));
        const unsigned char b = fold_letter(static_cast<unsigned char>(*right++));
        if (a != b)
            return false;
        if (a == 0u)
            return true;
    }
}

[[nodiscard]] const char* word_at(const CommandWords& words, int32_t index) {
    if (index < 0 || index >= words.count)
        return empty_text;
    return require(words.words[static_cast<std::size_t>(index)], "command word");
}

void view_from_point(
    const KingdomsGame& game, const CellPoint& point, const MapScriptHooks& hooks
) {
    const int32_t x = high_half(point.x) - half_bits(game.map_x);
    const int32_t y = high_half(point.z) - half_bits(game.map_y);
    require(hooks.set_view, "view")(hooks.context, x, y, 0);
}

[[nodiscard]] KingdomsPlayer& seat_at(KingdomsGame& game, int32_t index) {
    if (index < 0 || index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("seat");
    return game.players[index];
}

[[nodiscard]] const KingdomsPlayerInfo&
info_of(const MapScriptHooks& hooks, const KingdomsPlayer& player) {
    const KingdomsPlayerInfo* info =
        require(hooks.player_info, "player info")(hooks.context, player);
    if (info == nullptr)
        not_implemented("player info");
    return *info;
}

[[nodiscard]] uint16_t commander_type(
    const KingdomsGame& game, const MapScriptHooks& hooks, const KingdomsPlayer& player
) {
    const uint8_t side = info_of(hooks, player).side;
    if (side >= OA_KINGDOMS_SIDE_SLOT_COUNT)
        not_implemented("side index");
    const char* name = game.sides[side].commander;
    return static_cast<uint16_t>(require(hooks.type_id, "unit type")(hooks.context, name));
}

void place_commander(
    const MapScriptHooks& hooks, uint8_t player, uint16_t type, const CellPoint& point
) {
    (void)core::units::sim_place_unit(
        *require(hooks.units, "unit environment"),
        player,
        type,
        point.x,
        point.y,
        point.z,
        1,
        1,
        0,
        0,
        1
    );
}

[[noreturn]] void missing_start(const MapScriptHooks& hooks, int32_t start_number) {
    char text[0x8c] = {};
    std::snprintf(
        text,
        sizeof text,
        "Error: Could not find start position number %i on the map!",
        start_number
    );
    require(hooks.show_start_error, "start error")(hooks.context, text);
    std::exit(1);
}

[[nodiscard]] bool marker_or_missing(
    const MapScriptHooks& hooks, KingdomsGame& game, CellPoint& point, int32_t index
) {
    return require(hooks.marker_point, "start marker")(hooks.context, game, point, index) != 0;
}

void scatter_start(KingdomsGame& game, uint32_t& minstd_state, CellPoint& point) {
    const uint32_t across = oa::base::game_math::random_bounded(
        minstd_state, static_cast<uint32_t>(game.map_pixels_x) - start_inset
    );
    const uint32_t down = oa::base::game_math::random_bounded(
        minstd_state, static_cast<uint32_t>(game.map_pixels_y) - start_inset
    );
    point.x = static_cast<int32_t>((across + start_margin) << 16);
    point.y = 0;
    point.z = static_cast<int32_t>((down + start_margin) << 16);
}

[[nodiscard]] bool skirmish_seat(const KingdomsPlayer& player) {
    if (player.occupied == 0)
        return false;
    if (player.status != 1 && player.status != 2 && player.status != 3)
        return false;
    return player.index != OA_KINGDOMS_PLAYER_COUNT;
}

void refresh_map_sight(
    KingdomsGame& game, const KingdomsMatchSettings& settings, const MapScriptHooks& hooks
) {
    auto& env = *require(hooks.units, "unit environment");
    KingdomsUnit* last = env.unit_count > 0 ? env.units + (env.unit_count - 1) : nullptr;
    visibility::refill_sight(
        game,
        settings,
        env.units,
        last,
        *require(hooks.sight_buffers, "sight buffers"),
        *require(env.sight_queue, "sight queue"),
        *require(env.sight, "sight calls")
    );
}

void place_multiplayer(
    KingdomsGame& game,
    KingdomsMatchSettings& settings,
    uint32_t& minstd_state,
    const MapScriptHooks& hooks
) {
    CellPoint remembered{};
    for (int32_t index = 0; index < OA_KINGDOMS_PLAYER_COUNT; ++index) {
        KingdomsPlayer& player = game.players[index];
        if (player.occupied == 0)
            continue;
        if (player.status != 1 && player.status != 2)
            continue;
        const KingdomsPlayerInfo& info = info_of(hooks, player);
        if ((info.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0)
            continue;
        CellPoint point{};
        if (!marker_or_missing(hooks, game, point, player.roster_flag))
            scatter_start(game, minstd_state, point);
        if (player.occupied != 0 && player.status == 1)
            remembered = point;
        const uint16_t type = commander_type(game, hooks, player);
        place_commander(hooks, player.index, type, point);
    }
    if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("local seat");
    const KingdomsPlayer& local = game.players[game.local_seat];
    const KingdomsPlayerInfo& local_info = info_of(hooks, local);
    int32_t view_x = 0;
    int32_t view_y = 0;
    if ((local_info.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0) {
        settings.mapping_on = 0;
        settings.los_on = 0;
        refresh_map_sight(game, settings, hooks);
        view_x = half_bits(game.map_x);
        view_y = half_bits(game.map_y);
    } else {
        view_x = high_half(remembered.x) - half_bits(game.map_x);
        view_y = high_half(remembered.z) - half_bits(game.map_y);
    }
    require(hooks.set_view, "view")(hooks.context, view_x, view_y, 0);
    require(hooks.finish_starts, "match finish")(hooks.context, finish_first, finish_second);
}

void place_skirmish(
    KingdomsGame& game, const KingdomsMatchSettings& settings, const MapScriptHooks& hooks
) {
    if (settings.random_start_locations != 0) {
        int32_t numbers[OA_KINGDOMS_PLAYER_COUNT]{};
        int32_t count = 0;
        for (int32_t index = 0; index < OA_KINGDOMS_PLAYER_COUNT; ++index) {
            if (!skirmish_seat(game.players[index]))
                continue;
            numbers[count] = count;
            ++count;
        }
        auto& env = *require(hooks.units, "unit environment");
        auto* seed = require(env.slot_seed, "runtime seed");
        using oa::base::rand15::rand15_step;
        if (count > 2 || rand15_step(seed) * 2 / 0x8000 != 0) {
            mission_state::sim_shuffle_dword_span(
                std::span(numbers).first(static_cast<size_t>(count)), *seed
            );
        }
        int32_t cursor = 0;
        for (int32_t index = 0; index < OA_KINGDOMS_PLAYER_COUNT; ++index) {
            if (!skirmish_seat(game.players[index]))
                continue;
            map_script::sim_place_player_start(game, index, numbers[cursor], hooks);
            ++cursor;
        }
        return;
    }
    int32_t ordinal = 0;
    for (int32_t index = 0; index < OA_KINGDOMS_PLAYER_COUNT; ++index) {
        if (!skirmish_seat(game.players[index]))
            continue;
        map_script::sim_place_player_start(game, index, ordinal, hooks);
        ++ordinal;
    }
}

[[nodiscard]] KingdomsUnit* unit_at(std::span<KingdomsUnit> units, uint16_t id) {
    if (id == 0 || static_cast<std::size_t>(id) >= units.size())
        return nullptr;
    return &units[id];
}

[[nodiscard]] bool unit_selectable(const KingdomsUnit& unit) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return false;
    return (unit.flags & mission_skip) == 0;
}

[[nodiscard]] KingdomsPlayer* seat_of(const MapScriptHooks& hooks, const KingdomsUnit& unit) {
    return require(hooks.unit_seat, "unit seat")(hooks.context, unit);
}

[[nodiscard]] bool seat_playing(const KingdomsPlayer& seat) {
    return seat.occupied != 0 && (seat.status == 1 || seat.status == 2);
}

[[nodiscard]] int32_t shake_frames(int32_t value) noexcept {
    uint32_t tripled = static_cast<uint32_t>(value);
    tripled = tripled + tripled * 2u;
    uint32_t times = tripled + tripled * 4u;
    times <<= 1;
    const int64_t product = static_cast<int64_t>(static_cast<int32_t>(0x10624dd3)) *
                            static_cast<int64_t>(static_cast<int32_t>(times));
    int32_t high = static_cast<int32_t>(product >> 32);
    high >>= 6;
    high += static_cast<int32_t>(static_cast<uint32_t>(high) >> 31);
    return high;
}

[[nodiscard]] float scale_percent(int32_t percent) noexcept {
    using oa::base::game_math::Precision;
    using oa::base::game_math::multiply;
    using oa::base::game_math::to_double;
    using oa::base::game_math::to_extended;
    const auto scaled = multiply(
        to_extended(percent), to_extended(static_cast<double>(hundredth)), Precision::bits_53
    );
    return static_cast<float>(to_double(scaled));
}

[[nodiscard]] float scale_mana(float mana_max, int32_t percent) noexcept {
    constexpr uint32_t sign = 0x80000000u;
    constexpr uint32_t infinity = 0x7f800000u;
    constexpr uint32_t quiet = 0x00400000u;
    const uint32_t bits = std::bit_cast<uint32_t>(mana_max);
    const uint32_t magnitude = bits & ~sign;
    if (magnitude > infinity)
        return std::bit_cast<float>(bits | quiet);
    if (magnitude == infinity) {
        if (percent == 0)
            return std::bit_cast<float>(sign | infinity | quiet);
        return std::bit_cast<float>(percent < 0 ? bits ^ sign : bits);
    }
    using oa::base::game_math::Precision;
    using oa::base::game_math::multiply;
    using oa::base::game_math::to_double;
    using oa::base::game_math::to_extended;
    const auto widened = multiply(
        to_extended(static_cast<double>(mana_max)), to_extended(percent), Precision::bits_53
    );
    const auto scaled =
        multiply(widened, to_extended(static_cast<double>(hundredth)), Precision::bits_53);
    return static_cast<float>(to_double(scaled));
}

struct CommandIn {
    MapScript& script;
    KingdomsGame& game;
    std::span<KingdomsUnit> units;
    const char* command{};
    int32_t& argc;
    uint32_t* argv{};
    const MapScriptHooks& hooks;
    const CommandWords& words;
};

[[nodiscard]] uint32_t command_create(CommandIn& in) {
    uint8_t player = 0;
    int16_t coord_x = 0;
    int16_t coord_z = 0;
    if (in.argc == 2) {
        player = in.game.local_seat;
        coord_x = static_cast<int16_t>(in.argv[0]);
        coord_z = static_cast<int16_t>(in.argv[1]);
    } else if (in.argc == 3) {
        player = static_cast<uint8_t>(in.argv[0]);
        coord_x = static_cast<int16_t>(in.argv[1]);
        coord_z = static_cast<int16_t>(in.argv[2]);
    } else {
        return 0;
    }
    const KingdomsUnitDef* def = require(in.hooks.find_def, "unit definition by name")(
        in.hooks.context, word_at(in.words, 1)
    );
    if (def == nullptr)
        return 0;
    CellPoint point{};
    const uint32_t x_sum = static_cast<uint32_t>(
        static_cast<int32_t>(def->footprint_x) + static_cast<int32_t>(coord_x) * 2
    );
    const uint32_t z_sum = static_cast<uint32_t>(
        static_cast<int32_t>(def->footprint_z) + static_cast<int32_t>(coord_z) * 2
    );
    point.x = static_cast<int32_t>(x_sum << 19);
    point.z = static_cast<int32_t>(z_sum << 19);
    map::map_snap_immobile_to_cell(
        *def, point.x, point.y, point.z, *require(in.hooks.heights, "cell heights")
    );
    KingdomsUnit* placed = core::units::sim_place_unit(
        *require(in.hooks.units, "unit environment"),
        player,
        def->id,
        point.x,
        point.y,
        point.z,
        1,
        1,
        0,
        0,
        1
    );
    if (placed == nullptr)
        return 0;
    return placed->slot_index;
}

[[nodiscard]] uint32_t command_set_mission(CommandIn& in) {
    if (in.argc != 1)
        return 0;
    const uint16_t id = static_cast<uint16_t>(in.argv[0]);
    if (id == 0)
        return 0;
    KingdomsUnit* unit = unit_at(in.units, id);
    if (unit == nullptr || !unit_selectable(*unit))
        return 0;
    KingdomsPlayer* seat = seat_of(in.hooks, *unit);
    if (seat == nullptr || !seat_playing(*seat))
        return 0;
    if (!in.hooks.order_text && in.hooks.missing_command) {
        *in.hooks.missing_command = "sim_parse_order_text";
        return 0;
    }
    const auto& def = *require(
        require(in.hooks.unit_def, "unit definition")(in.hooks.context, *unit), "unit definition"
    );
    std::span<const int16_t> build_ids{};
    if (static_cast<int32_t>(def.build_list_a) > 0) {
        if (def.id >= in.hooks.build_lists.size() ||
            in.hooks.build_lists[def.id].size() < def.build_list_a)
            not_implemented("build list");
        build_ids = in.hooks.build_lists[def.id].first(def.build_list_a);
    }
    orders::sim_parse_order_text(
        *require(in.hooks.order_text, "order text"),
        *unit,
        def,
        build_ids,
        in.command + set_mission_length,
        {},
        in.hooks.mission_scale
    );
    return 0;
}

[[nodiscard]] uint32_t command_attack(CommandIn& in) {
    if (in.argc != attribute_count)
        return 0;
    KingdomsUnit* attacker = unit_at(in.units, static_cast<uint16_t>(in.argv[0]));
    KingdomsUnit* target = unit_at(in.units, static_cast<uint16_t>(in.argv[1]));
    if (attacker == nullptr || target == nullptr)
        return 0;
    if (!unit_selectable(*attacker) || !unit_selectable(*target))
        return 0;
    KingdomsPlayer* seat = seat_of(in.hooks, *attacker);
    if (seat == nullptr || !seat_playing(*seat))
        return 0;
    auto& queue = *require(in.hooks.queue, "order queue");
    const uint8_t mark = orders::sim_choose_order_script(
        *require(queue.choice_hooks, "order choice"),
        in.game,
        *require(queue.choice_view, "order view"),
        queue.assist_mode,
        3,
        *attacker,
        target,
        nullptr,
        0
    );
    if (mark != 0)
        orders::order_issue_built(
            mark, 1, *attacker, target, nullptr, 0, 0, 0, 0, nullptr, nullptr, queue
        );
    return 0;
}

[[nodiscard]] uint32_t command_write_value(CommandIn& in) {
    ScriptValue value{};
    require(in.hooks.open_value, "script value")(in.hooks.context, value, 0, value_name);
    require(in.hooks.transfer_value, "script value")(
        in.hooks.context, value, word_at(in.words, 1), in.argv, 0
    );
    require(in.hooks.close_value, "script value")(in.hooks.context, value);
    return 0;
}

[[nodiscard]] uint32_t command_read_value(CommandIn& in) {
    ScriptValue value{};
    require(in.hooks.open_value, "script value")(in.hooks.context, value, 1, value_name);
    const int32_t extra = in.argv == nullptr ? 0 : static_cast<int32_t>(in.argv[0]);
    require(in.hooks.transfer_value, "script value")(
        in.hooks.context, value, word_at(in.words, 1), &in.argc, extra
    );
    const int32_t read = in.argc;
    require(in.hooks.close_value, "script value")(in.hooks.context, value);
    return static_cast<uint32_t>(read);
}

[[nodiscard]] uint32_t command_set_trigger(CommandIn& in) {
    if (in.script.trigger_count == trigger_slot_count)
        return 0;
    const int32_t index = static_cast<int32_t>(in.argv[0]);
    if (index < 0 || index >= trigger_slot_count)
        not_implemented("trigger list");
    if (in.script.trigger_filled[static_cast<std::size_t>(index)] != 0)
        return 0;
    TriggerRect& rect = in.script.triggers[static_cast<std::size_t>(index)];
    const uint32_t origin =
        pack_cells(static_cast<int16_t>(in.argv[1]), static_cast<int16_t>(in.argv[2]));
    if (in.argc == 4) {
        map_script::store_trigger_radius(rect, origin, static_cast<int32_t>(in.argv[3]));
    } else {
        const uint32_t far =
            pack_cells(static_cast<int16_t>(in.argv[3]), static_cast<int16_t>(in.argv[4]));
        map_script::store_trigger_rectangle(rect, origin, far);
    }
    in.script.trigger_filled[static_cast<std::size_t>(index)] = 1;
    ++in.script.trigger_count;
    return static_cast<uint32_t>(index);
}

[[nodiscard]] uint32_t command_remove_trigger(CommandIn& in) {
    const int32_t index = static_cast<int32_t>(in.argv[0]);
    if (index < 0 || index >= trigger_slot_count)
        not_implemented("trigger list");
    if (in.script.trigger_filled[static_cast<std::size_t>(index)] == 0)
        return 0;
    in.script.trigger_filled[static_cast<std::size_t>(index)] = 0;
    --in.script.trigger_count;
    const uint32_t mask = ~(1u << index);
    for (KingdomsUnit& unit : in.units) {
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
            continue;
        unit.trigger_bits &= mask;
    }
    return 0;
}

[[nodiscard]] uint32_t command_get_utype(CommandIn& in) {
    const uint32_t type =
        require(in.hooks.type_id, "unit type")(in.hooks.context, word_at(in.words, 1));
    return type & 0xffffu;
}

[[nodiscard]] uint32_t command_capture(CommandIn& in) {
    const uint16_t id = static_cast<uint16_t>(in.argv[0]);
    if (id == 0)
        return 0;
    KingdomsUnit* unit = unit_at(in.units, id);
    if (unit == nullptr || !unit_selectable(*unit))
        return 0;
    const uint8_t owner = static_cast<uint8_t>(in.argv[1]);
    if (owner >= OA_KINGDOMS_PLAYER_COUNT)
        return 0;
    KingdomsPlayer& seat = in.game.players[owner];
    if (!skirmish_seat(seat))
        return 0;
    if (seat.unit_limit == 0 && seat.units_built != 0)
        return 0;
    const KingdomsPlayerInfo& info = info_of(in.hooks, seat);
    if ((info.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0)
        return 0;
    const uint32_t result =
        require(in.hooks.convert_unit, "convert unit")(in.hooks.context, *unit, seat, 0);
    return result & 0xffffu;
}

[[nodiscard]] uint32_t command_set_attribute(CommandIn& in) {
    if (in.argc != attribute_count)
        return 0;
    const uint16_t id = static_cast<uint16_t>(in.argv[0]);
    if (id == 0)
        return 0;
    KingdomsUnit* unit = unit_at(in.units, id);
    if (unit == nullptr || (unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return 0;
    if (in.words.count != attribute_count)
        return 0;
    const int32_t percent = static_cast<int32_t>(in.argv[1]);
    const char* attribute = word_at(in.words, 1);
    if (same_text(attribute, "HealthPercentage")) {
        const KingdomsUnitDef* def =
            require(in.hooks.unit_def, "unit definition")(in.hooks.context, *unit);
        if (def == nullptr)
            not_implemented("unit definition");
        const uint32_t product =
            static_cast<uint32_t>(def->max_damage) * static_cast<uint32_t>(percent);
        unit->health = static_cast<int16_t>(static_cast<uint16_t>(product / 100u));
        return 0;
    }
    if (same_text(attribute, "ManaPercentage")) {
        const float scaled = scale_mana(unit->mana_max, percent);
        unit->mana_current = scaled;
        if (scaled > unit->mana_max)
            unit->mana_current = unit->mana_max;
        return 0;
    }
    if (same_text(attribute, "AttackPercentage")) {
        unit->attack_scale = scale_percent(percent);
        return 0;
    }
    if (same_text(attribute, "ArmorPercentage")) {
        unit->armor_scale = scale_percent(percent);
        return 0;
    }
    return 0;
}

} // namespace

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

namespace map_script {

void store_trigger_rectangle(TriggerRect& rect, uint32_t origin, uint32_t far) noexcept {
    rect.origin_x = static_cast<int16_t>(origin);
    rect.origin_z = static_cast<int16_t>(origin >> 16);
    rect.far_x = static_cast<int16_t>(far);
    rect.far_z = static_cast<int16_t>(far >> 16);
    rect.radius = 0;
}

void store_trigger_radius(TriggerRect& rect, uint32_t origin, int32_t radius) noexcept {
    rect.origin_x = static_cast<int16_t>(origin);
    rect.origin_z = static_cast<int16_t>(origin >> 16);
    rect.radius = radius;
}

bool unit_in_trigger(const TriggerRect& rect, const KingdomsUnit& unit) {
    if (rect.radius != 0) {
        const int32_t step_x = static_cast<int32_t>(unit.cell[0]) - rect.origin_x;
        const int32_t step_z = static_cast<int32_t>(unit.cell[1]) - rect.origin_z;
        const int32_t distance = orders::sim_order_axis_reach(step_x, step_z);
        return distance <= rect.radius;
    }
    const int16_t cell_x = unit.cell[0];
    const int16_t cell_z = unit.cell[1];
    if (cell_x < rect.origin_x || cell_x > rect.far_x)
        return false;
    if (cell_z < rect.origin_z)
        return false;
    return cell_z <= rect.far_z;
}

TriggerRect& sim_load_trigger_rect(TriggerRect& rect, Bank* account) {
    rect.origin_x = static_cast<int16_t>(bank_get_int(account, "PosX", 0));
    rect.origin_z = static_cast<int16_t>(bank_get_int(account, "PosZ", 0));
    rect.far_x = static_cast<int16_t>(bank_get_int(account, "FarCornerX", 0));
    rect.far_z = static_cast<int16_t>(bank_get_int(account, "FarCornerZ", 0));
    rect.radius = bank_get_int(account, "Radius", 0);
    return rect;
}

void sim_save_trigger_rect(const TriggerRect& rect, Bank* account) {
    bank_set_int(account, "PosX", rect.origin_x);
    bank_set_int(account, "PosZ", rect.origin_z);
    bank_set_int(account, "FarCornerX", rect.far_x);
    bank_set_int(account, "FarCornerZ", rect.far_z);
    bank_set_int(account, "Radius", rect.radius);
}

MapScript& prepare_map_script(MapScript& script, const char* title, const MapScriptHooks& hooks) {
    require(hooks.init_script, "script title")(hooks.context, script, title);
    script.triggers = {};
    script.trigger_filled = {};
    script.trigger_count = 0;
    return script;
}

MapScriptHolder&
sim_create_map_script(MapScriptHolder& holder, void* registry, const MapScriptHooks& hooks) {
    holder.loaded = 0;
    prepare_map_script(holder.script, "Map Script", hooks);
    require(hooks.alloc_script_state, "script state")(hooks.context, holder.script, registry);
    return holder;
}

void sim_save_map_script(MapScriptHolder& holder, Bank* account, const MapScriptHooks& hooks) {
    bank_open_account(account, "MapScript");
    bank_open_blob_name(account, "MapScriptData");
    require(hooks.save_pieces, "save script")(hooks.context, holder.script, account);
    sim_save_map_triggers(holder.script, account);
}

void sim_load_map_script(MapScriptHolder& holder, Bank* account, const MapScriptHooks& hooks) {
    holder.loaded = 1;
    if (!bank_open_account(account, "MapScript") || !bank_open_blob_name(account, "MapScriptData"))
        return;
    require(hooks.load_pieces, "load script")(hooks.context, holder.script, account);
    sim_load_map_triggers(holder.script, account);
}

void sim_script_unit_destroyed(
    MapScriptHolder& holder, const KingdomsUnit& unit, const MapScriptHooks& hooks
) {
    require(hooks.invoke, "script call")(
        hooks.context, holder.script, "UnitDestroyed", 0, 1, 1, unit.slot_index, 0, 0, 0
    );
}

void sim_script_map_start(
    MapScriptHolder& holder, KingdomsGame& game, const MapScriptHooks& hooks
) {
    if (holder.loaded != 0)
        return;
    if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("local seat");
    const int32_t roster = game.players[game.local_seat].roster_flag;
    require(hooks.invoke, "script call")(
        hooks.context, holder.script, "Start", 0, 1, 1, roster, 0, 0, 0
    );
    CellPoint point{};
    if (marker_or_missing(hooks, game, point, roster))
        view_from_point(game, point, hooks);
    else
        require(hooks.set_view, "view")(hooks.context, 0, 0, 0);
}

void sim_place_player_start(
    KingdomsGame& game, int32_t player_index, int32_t start_number, const MapScriptHooks& hooks
) {
    CellPoint point{};
    if (!marker_or_missing(hooks, game, point, start_number))
        missing_start(hooks, start_number);
    KingdomsPlayer& player = seat_at(game, player_index);
    const uint16_t type = commander_type(game, hooks, player);
    player.roster_flag = static_cast<uint8_t>(start_number);
    place_commander(hooks, static_cast<uint8_t>(player_index), type, point);
    if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("local seat");
    if (player_index == game.local_seat)
        view_from_point(game, point, hooks);
}

void place_match_starts(
    MapScriptHolder& holder,
    KingdomsGame& game,
    KingdomsMatchSettings& settings,
    uint32_t& minstd_state,
    const MapScriptHooks& hooks
) {
    const auto& env = *require(hooks.units, "unit environment");
    const int32_t kind =
        oa::data::mission_bind::campaign_kind(require(env.mission, "mission header"));
    if (kind == 2) {
        if (holder.loaded != 0)
            return;
        place_skirmish(game, settings, hooks);
        return;
    }
    if (kind != 3)
        return;
    place_multiplayer(game, settings, minstd_state, hooks);
}

void sim_script_unit_created(MapScript& script, KingdomsUnit& unit, const MapScriptHooks& hooks) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    if ((unit.flags & mission_skip) != 0)
        return;
    if (!build_finished(unit.build_remaining))
        return;
    if ((unit.trigger_bits & OA_KINGDOMS_UNIT_TRIGGER_ARMED) == 0) {
        unit.trigger_bits |= OA_KINGDOMS_UNIT_TRIGGER_ARMED;
        require(hooks.invoke, "script call")(
            hooks.context, script, "UnitCreated", 0, 1, 2, unit.slot_index, unit.seat_byte, 0, 0
        );
    }
    int32_t remaining = script.trigger_count;
    for (int32_t index = 0; index < trigger_slot_count && remaining > 0; ++index) {
        if (script.trigger_filled[static_cast<std::size_t>(index)] == 0)
            continue;
        --remaining;
        const uint32_t bit = 1u << index;
        if ((unit.trigger_bits & bit) != 0)
            continue;
        if (!unit_in_trigger(script.triggers[static_cast<std::size_t>(index)], unit))
            continue;
        unit.trigger_bits |= bit;
        require(hooks.invoke, "script call")(
            hooks.context, script, "TriggerHit", 0, 1, 3, index, unit.slot_index, unit.seat_byte, 0
        );
    }
}

void sim_save_map_triggers(const MapScript& script, Bank* account) {
    for (int32_t index = 0; index < trigger_slot_count; ++index) {
        if (script.trigger_filled[static_cast<std::size_t>(index)] == 0)
            continue;
        char name[16] = {};
        std::snprintf(name, sizeof name, "Trigger%i", index);
        bank_open_account(account, name);
        sim_save_trigger_rect(script.triggers[static_cast<std::size_t>(index)], account);
    }
}

void sim_load_map_triggers(MapScript& script, Bank* account) {
    script.trigger_count = 0;
    for (int32_t index = 0; index < trigger_slot_count; ++index) {
        char name[16] = {};
        std::snprintf(name, sizeof name, "Trigger%i", index);
        if (!bank_open_account(account, name))
            continue;
        sim_load_trigger_rect(script.triggers[static_cast<std::size_t>(index)], account);
        script.trigger_filled[static_cast<std::size_t>(index)] = 1;
        ++script.trigger_count;
    }
}

int32_t play_mission_cue(
    const KingdomsGame& game, const char* name, int32_t kind, const MapScriptHooks& hooks
) {
    const int32_t bits = kind & 7;
    if (bits <= 1) {
        const int32_t gap = require(hooks.sound_gap, "sound gap")(hooks.context, game);
        if (gap == 0)
            return 0;
    }
    require(hooks.play_named_sound, "named sound")(hooks.context, name, bits, 0, cue_volume);
    return 0;
}

void cob_set_mission_value(
    KingdomsGame& game,
    KingdomsMatchSettings& settings,
    mission_end::EndLists& lists,
    int32_t selector,
    int32_t value,
    const MapScriptHooks& hooks
) {
    constexpr uint8_t custom_scoring = 4;
    switch (selector) {
    case 2:
        mission_end::sim_latch_scripted_end(lists, static_cast<uint32_t>(value));
        break;
    case 15:
        settings.mapping_on = value != 0;
        refresh_map_sight(game, settings, hooks);
        break;
    case 16:
        settings.los_on = value != 0;
        refresh_map_sight(game, settings, hooks);
        break;
    case 40:
        game.players[0].score = static_cast<uint32_t>(value);
        game.send_enable |= custom_scoring;
        break;
    }
}

uint32_t cob_get_mission_value(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    std::span<KingdomsUnit> units,
    int32_t selector,
    int32_t first,
    const MapScriptHooks& hooks
) {
    constexpr uint32_t ticks_per_second = 30;
    constexpr uint32_t cell_shift = 20;
    constexpr uint32_t missing_seat = 10;
    switch (selector) {
    case 1:
        return game.sim_tick / ticks_per_second;
    case 5:
        return seat_at(game, first).unit_limit;
    case 6:
        return game.alive_count;
    case 7:
        return static_cast<uint16_t>(game.units_per_player);
    case 10:
    case 11: {
        CellPoint point{};
        if (!marker_or_missing(hooks, game, point, first))
            return 0;
        return static_cast<uint32_t>(selector == 10 ? point.x : point.z) >> cell_shift;
    }
    case 15:
        return settings.mapping_on;
    case 16:
        return settings.los_on;
    case 20:
        return static_cast<uint32_t>(game.map_tiles_x);
    case 21:
        return static_cast<uint32_t>(game.map_tiles_y);
    case 30:
    case 31:
    case 35:
    case 36: {
        const auto* unit = unit_at(units, static_cast<uint16_t>(first));
        if (!unit || (unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
            return selector == 31 ? missing_seat : 0;
        if (selector == 30)
            return unit->type_index;
        if (selector == 31)
            return unit->seat_byte;
        return static_cast<uint32_t>(unit->cell[selector == 35 ? 0 : 1]);
    }
    case 40:
        return seat_at(game, first).score;
    case 41:
        return info_of(hooks, seat_at(game, first)).side;
    default:
        return 0;
    }
}

uint32_t sim_exec_mission_command(
    MapScript& script,
    KingdomsGame& game,
    std::span<KingdomsUnit> units,
    const char* command,
    int32_t& argc,
    uint32_t* argv,
    const MapScriptHooks& hooks
) {
    CommandWords words{};
    require(hooks.tokenize, "command words")(hooks.context, words, command, nullptr);
    const char* name = word_at(words, 0);
    CommandIn in{script, game, units, command, argc, argv, hooks, words};
    if (same_text(name, "Create"))
        return command_create(in);
    if (same_text(name, "Kill")) {
        core::pool::sim_kill_units_on_playing_seats(
            *require(hooks.units, "unit environment"), *require(hooks.deaths, "death calls")
        );
        return 0;
    }
    if (same_text(name, "SetMission"))
        return command_set_mission(in);
    if (same_text(name, "Attack"))
        return command_attack(in);
    if (same_text(name, "WriteValue"))
        return command_write_value(in);
    if (same_text(name, "ReadValue"))
        return command_read_value(in);
    if (same_text(name, "SetTrigger"))
        return command_set_trigger(in);
    if (same_text(name, "RemoveTrigger"))
        return command_remove_trigger(in);
    if (same_text(name, "GetUtype"))
        return command_get_utype(in);
    if (same_text(name, "Capture"))
        return command_capture(in);
    if (same_text(name, "ScreenShake")) {
        require(hooks.blend_view, "screen shake")(
            hooks.context,
            static_cast<int32_t>(argv[0]),
            shake_frames(static_cast<int32_t>(argv[1]))
        );
        return 0;
    }
    if (same_text(name, "SetAttribute"))
        return command_set_attribute(in);
    return 0;
}

} // namespace map_script
} // namespace oa::kingdoms::sim::scenario
