// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Scenario scripts, rule packing, unit placement and per-seat totals.

#include "oa/kingdoms/sim/scenario/scenario_script.hpp"

#include "oa/kingdoms/sim/scenario.hpp"
#include "oa/base/bytes.hpp"
#include "oa/base/game_math.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/health/experience.hpp"

#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace oa::kingdoms::sim::scenario {
namespace {

constexpr float scenario_percent = 0.01f;

/// Stops when the match did not bind a service used by this scenario.
template <class T>
T required(T service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

/// Ends a load that cannot fit in the match's storage.
[[noreturn]] void scenario_full(const char* list) {
    std::fprintf(stderr, "scenario %s full\n", list);
    std::abort();
}

/// Copies one terminated file name, including the terminator.
template <size_t N>
void store_scenario_name(char (&out)[N], const char* in) {
    for (size_t i = 0; i < N; ++i) {
        out[i] = in[i];
        if (!out[i])
            return;
    }
    scenario_full("name");
}

/// Converts a signed cell and footprint to the centre in 16.16 coordinates.
int32_t cell_centre(const uint8_t* cell, int16_t footprint) {
    constexpr uint32_t half_cell = 0x80000;
    const int16_t coordinate = static_cast<int16_t>(oa::base::bytes::load_le16(cell));
    return static_cast<int32_t>(static_cast<uint32_t>(coordinate * 2 + footprint) * half_cell);
}

/// Reads a placement and resolves its definition before snapping it to the map.
ScenarioUnit scenario_placement(const ScenarioScript& cart, const ScenarioFileUnit& input) {
    using oa::base::bytes::load_le32;
    ScenarioUnit row{};
    store_scenario_name(row.name, input.name);
    store_scenario_name(row.instance, input.instance);
    const auto* definition = required(cart.find_definition, "find scenario unit definition")(
        cart.files.context, row.name
    );
    const auto& def = *required(definition, "scenario unit definition");
    int32_t x = cell_centre(input.cell_x, def.footprint_x);
    int32_t z = cell_centre(input.cell_z, def.footprint_z);
    int32_t y = 0;
    map::map_snap_immobile_to_cell(def, x, y, z, cart.heights);
    row.position = {x, y, z};
    row.health = static_cast<int32_t>(load_le32(input.health));
    row.armor = static_cast<int32_t>(load_le32(input.armor));
    row.attack = static_cast<int32_t>(load_le32(input.attack));
    row.level = static_cast<int32_t>(load_le32(input.level));
    row.seat = static_cast<int32_t>(load_le32(input.seat));
    return row;
}

/// Increments the first matching type or appends a new type with a count of one.
map::ListWords add_scenario_count(ScenarioScript& cart, map::ListWords list, uint16_t type) {
    constexpr int32_t stride = sizeof(ScenarioCount);
    if (list.cap == 0) {
        if (!cart.definition_count || cart.definition_count > cart.counts.size() - cart.counts_used)
            scenario_full("type counts");
        list.begin = static_cast<int32_t>(cart.counts_used * stride);
        list.end = list.begin;
        cart.counts_used += cart.definition_count;
        list.cap = static_cast<int32_t>(cart.counts_used * stride);
    }
    for (int32_t at = list.begin; at < list.end; at += stride) {
        auto& item = cart.counts[static_cast<size_t>(at / stride)];
        if (item.type_index == type) {
            item.count += 1u;
            return list;
        }
    }
    if (list.end >= list.cap)
        scenario_full("type counts");
    cart.counts[static_cast<size_t>(list.end / stride)] = {type, 1};
    list.end += stride;
    return list;
}

} // namespace

ScenarioScript& sim_open_scenario_script(ScenarioScript& cart, const char* path) {
    cart.loaded = 0;
    cart.area_count = 0;
    cart.counts_used = 0;
    cart.type_count = 0;
    store_scenario_name(cart.path, path);
    cart.starting = false;
    cart.last_second = 0;
    sim_read_scenario_file(cart);
    return cart;
}

void sim_close_scenario_script(ScenarioScript& cart) noexcept {
    cart.type_count = 0;
    for (int32_t i = 0; i < cart.area_count; ++i)
        map::release_member_buffers(cart.areas[i]);
    cart.area_count = 0;
    cart.counts_used = 0;
}

void sim_read_scenario_file(ScenarioScript& cart) {
    const auto& files = cart.files;
    void* file = required(files.open_file, "open scenario")(files.context, cart.path);
    if (!file)
        return;
    const auto read = required(files.read_file, "read scenario");
    const auto word = [&]() {
        uint8_t bytes[4]{};
        read(files.context, file, bytes, sizeof bytes);
        return oa::base::bytes::load_le32(bytes);
    };
    const float version = std::bit_cast<float>(word());
    if (std::isnan(version) || version == 1.f) {
        const int32_t names = static_cast<int32_t>(word());
        for (int32_t i = 0; i < names; ++i) {
            char name[256]{};
            read(files.context, file, name, sizeof name);
            ScenarioType entry{};
            entry.health = static_cast<int32_t>(word());
            entry.armor = static_cast<int32_t>(word());
            entry.attack = static_cast<int32_t>(word());
            entry.level = static_cast<int32_t>(word());
            store_scenario_name(entry.name, name);
            if (cart.type_count >= cart.types.size())
                scenario_full("types");
            cart.types[cart.type_count++] = entry;
        }
        const int32_t units = static_cast<int32_t>(word());
        cart.units_ready = true;
        cart.unit_count = 0;
        for (int32_t i = 0; i < units; ++i) {
            ScenarioFileUnit input{};
            read(files.context, file, &input, sizeof input);
            const auto row = scenario_placement(cart, input);
            if (cart.unit_count >= cart.units.size())
                scenario_full("units");
            cart.units[cart.unit_count++] = row;
        }
    }
    required(files.close_file, "close scenario")(files.context, file);
}

void sim_apply_scenario_scales(
    const ScenarioScript& cart, KingdomsUnit* unit, const KingdomsUnitDef& definition
) noexcept {
    if (!unit)
        return;
    unit->attack_scale = 1.f;
    unit->armor_scale = 1.f;
    for (const auto& type : cart.types.first(cart.type_count)) {
        if (unit->type_index == type.type_index) {
            unit->armor_scale =
                static_cast<float>(static_cast<double>(type.armor) * scenario_percent);
            unit->attack_scale =
                static_cast<float>(static_cast<double>(type.attack) * scenario_percent);
            health::set_veteran_level(*unit, definition, type.level);
            return;
        }
    }
}

void sim_count_scenario_unit(ScenarioScript& cart, const KingdomsUnit& unit) noexcept {
    for (int32_t i = 0; i < cart.area_count; ++i) {
        auto& record = cart.areas[i];
        const uint8_t credit = unit.credit_seat;
        if (credit < OA_KINGDOMS_PLAYER_COUNT && credit != unit.seat_byte) {
            auto& slot = record.head.slots[credit];
            slot.first = add_scenario_count(cart, slot.first, unit.type_index);
        }
        const uint8_t seat = unit.seat_byte;
        if (seat < OA_KINGDOMS_PLAYER_COUNT) {
            auto& slot = record.head.slots[seat];
            slot.second = add_scenario_count(cart, slot.second, unit.type_index);
        }
    }
}

namespace {

enum class ConditionCode : int32_t {
    after_time = 1,
    before_time = 2,
    counter_above = 3,
    counter_below = 4,
    kills_above = 5,
    kills_below = 6,
    most_kills = 7,
    fewest_kills = 8,
    losses_above = 9,
    losses_below = 10,
    most_losses = 11,
    fewest_losses = 12,
    most_in_area = 13,
    fewest_in_area = 14,
    area_above = 15,
    area_below = 16,
    mark_above = 17,
    mark_below = 18,
    players_below = 21,
    players_above = 22,
    chance = 23,
    value_below = 24,
    value_above = 25,
    side = 26
};

/// Stops a map load when a rule would exceed the seat's storage.
[[noreturn]] void rule_list_full(const char* list) noexcept {
    std::fprintf(stderr, "scenario %s list full\n", list);
    std::abort();
}

} // namespace

int32_t sim_marker_point(
    std::span<const ScenarioMarker> markers, map::CellPoint& point, int32_t index
) noexcept {
    constexpr int32_t start_marker = 1;
    constexpr int32_t fixed_scale = 65536;
    for (const auto& marker : markers) {
        if (marker.kind == start_marker && marker.id == index) {
            point.x = marker.x * fixed_scale;
            point.z = marker.z * fixed_scale;
            point.y = 0;
            return 1;
        }
    }
    return 0;
}

PackedCondition sim_pack_condition(
    const map::AreaLoadRecord& seat, const map::AreaEntry& entry, const map::AreaHooks& hooks
) noexcept {
    PackedCondition condition{};
    condition.opcode = entry.head;
    const auto text = [&entry](std::size_t slot) {
        return reinterpret_cast<const char*>(entry.parts[slot]);
    };
    const auto unit_type = [&hooks](const char* name) {
        return static_cast<uint16_t>(
            required(hooks.find_unit_type, "find unit type")(hooks.context, name)
        );
    };
    const auto region = [&seat](const char* name) {
        return map::find_record_by_name(seat.areas, seat.area_count, name);
    };
    switch (static_cast<ConditionCode>(entry.head)) {
    case ConditionCode::after_time:
    case ConditionCode::before_time:
    case ConditionCode::players_below:
    case ConditionCode::players_above:
    case ConditionCode::chance:
    case ConditionCode::value_below:
    case ConditionCode::value_above:
    case ConditionCode::side:
        condition.first = oa::formats::tdf::parse_int(text(0));
        break;
    case ConditionCode::counter_above:
    case ConditionCode::counter_below:
        condition.first = oa::formats::tdf::parse_int(text(0));
        condition.second = oa::formats::tdf::parse_int(text(1));
        break;
    case ConditionCode::kills_above:
    case ConditionCode::kills_below:
    case ConditionCode::losses_above:
    case ConditionCode::losses_below:
        condition.first = oa::formats::tdf::parse_int(text(0));
        condition.unit_type = unit_type(text(1));
        break;
    case ConditionCode::most_kills:
    case ConditionCode::fewest_kills:
    case ConditionCode::most_losses:
    case ConditionCode::fewest_losses:
        condition.unit_type = unit_type(text(0));
        break;
    case ConditionCode::most_in_area:
    case ConditionCode::fewest_in_area:
        condition.unit_type = unit_type(text(0));
        condition.region = region(text(1));
        break;
    case ConditionCode::area_above:
    case ConditionCode::area_below:
        condition.first = oa::formats::tdf::parse_int(text(0));
        condition.unit_type = unit_type(text(1));
        condition.region = region(text(2));
        break;
    case ConditionCode::mark_above:
    case ConditionCode::mark_below:
        condition.mark = entry.parts[0][0];
        condition.first = oa::formats::tdf::parse_int(text(1));
        break;
    default:
        break;
    }
    return condition;
}

void sim_pack_rule(void* context, map::PackedPair* out, const map::KeptPair* kept) noexcept {
    auto& store = *static_cast<RulePackingStore*>(context);
    const auto& seat = *store.seat;
    constexpr uint8_t enabled = 1;
    constexpr unsigned tag_shift = 24;
    const auto tag = static_cast<uint8_t>(store.source_pair >> tag_shift);
    const auto first_condition = store.next_condition;
    const auto first_action = store.next_action;
    for (int32_t i = 0; i < kept->first_count; ++i) {
        if (i >= map::area_entry_limit || store.conditions.empty()) {
            rule_list_full("condition");
        }
        const auto condition = sim_pack_condition(seat, kept->first[i], store.hooks);
        store.conditions.front() = std::bit_cast<map::PackedRule>(condition);
        store.conditions = store.conditions.subspan(1);
        store.next_condition += sizeof(map::PackedRule);
    }
    for (int32_t i = 0; i < kept->second_count; ++i) {
        if (i >= map::area_entry_limit || store.actions.empty()) {
            rule_list_full("action");
        }
        const auto input = std::bit_cast<map::TypedInput>(kept->second[i]);
        map::decode_typed_fields(
            seat.areas, seat.area_count, store.actions.front(), input, store.hooks
        );
        store.actions = store.actions.subspan(1);
        store.next_action += sizeof(map::TypedField);
    }
    out->mark = enabled;
    out->rule_tag = tag;
    out->rule_begin = static_cast<int32_t>(first_condition);
    out->rule_end = static_cast<int32_t>(store.next_condition);
    out->rule_cap = out->rule_end;
    out->field_tag = tag;
    out->field_begin = static_cast<int32_t>(first_action);
    out->field_end = static_cast<int32_t>(store.next_action);
    out->field_cap = out->field_end;
}

namespace {

constexpr int32_t scenario_skirmish = 2;
constexpr int32_t scenario_multiplayer = 3;
constexpr uint8_t local_status = 1;
constexpr uint8_t remote_status = 2;
constexpr uint8_t reserve_status = 3;
constexpr uint32_t scenario_inset = 160;
constexpr uint32_t scenario_margin = 80;
constexpr int32_t scenario_fraction_bits = 16;
constexpr int32_t scenario_finish_first = 6;
constexpr int32_t scenario_finish_second = 3;

/// Resolves the seat's current player info.
const KingdomsPlayerInfo& scenario_player_info(
    const map_script::MapScriptHooks& script, const KingdomsGame& game, uint8_t seat
) {
    if (seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("scenario seat");
    return *required(
        required(script.player_info, "scenario player info")(script.context, game.players[seat]),
        "scenario player info"
    );
}

/// Only occupied playing seats without the open mark receive placements and areas.
bool scenario_playing(
    const map_script::MapScriptHooks& script, const KingdomsGame& game, uint8_t seat
) {
    const auto& player = game.players[seat];
    return player.occupied != 0 &&
           (player.status == local_status || player.status == remote_status) &&
           (scenario_player_info(script, game, seat).flags_hi & OA_KINGDOMS_INFO_HI_OPEN) == 0;
}

/// Numbers eligible seats and gives the preferred start to seat zero.
void assign_scenario_starts(KingdomsGame& game, int32_t preferred) {
    uint8_t next = 0;
    for (int32_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        auto& player = game.players[i];
        if (player.occupied == 0 ||
            (player.status != local_status && player.status != remote_status &&
             player.status != reserve_status) ||
            player.index == OA_KINGDOMS_PLAYER_COUNT)
            continue;
        player.roster_flag = next;
        if (next == preferred) {
            game.players[0].roster_flag = next;
            player.roster_flag = 0;
        }
        ++next;
    }
}

/// Draws one coordinate inset from both edges, in 16.16 world units.
int32_t scattered_coordinate(uint32_t& state, int32_t pixels) {
    const auto draw =
        oa::base::game_math::random_bounded(state, static_cast<uint32_t>(pixels) - scenario_inset);
    return static_cast<int32_t>((draw + scenario_margin) << scenario_fraction_bits);
}

/// Snaps one placement, then applies its name, veteran level and percentages.
void place_scenario_row(
    const ScenarioUnit& row,
    const KingdomsPlayer& player,
    const ScenarioScript& cart,
    core::units::UnitEnv& env,
    const ScenarioStartHooks& hooks
) {
    const auto& script = hooks.script;
    const uint32_t type = required(script.type_id, "scenario unit type")(script.context, row.name);
    const auto index = static_cast<uint16_t>(type);
    if (index >= env.def_count)
        not_implemented("scenario unit definition");
    const auto& definition = required(env.defs, "scenario unit definitions")[index];
    int32_t x = row.position.x;
    int32_t y = row.position.y;
    int32_t z = row.position.z;
    map::map_snap_immobile_to_cell(definition, x, y, z, cart.heights);
    auto* unit = core::units::sim_place_unit(env, player.index, type, x, y, z, 1, 1, 0, 0, 1);
    if (unit == nullptr)
        return;
    if (row.instance[0] != '\0')
        required(hooks.give_name, "scenario given name")(hooks.context, *unit, row.instance, 1);
    const auto& placed = *required(
        required(script.unit_def, "placed definition")(script.context, *unit), "placed definition"
    );
    health::set_veteran_level(*unit, placed, row.level);

    // Both products use a 53-bit significand until the final single precision store.
    unit->armor_scale =
        static_cast<float>(static_cast<double>(row.armor) * unit->armor_scale * scenario_percent);
    unit->attack_scale =
        static_cast<float>(static_cast<double>(row.attack) * unit->attack_scale * scenario_percent);
    const float scaled =
        static_cast<float>(static_cast<double>(row.health) * scenario_percent * unit->health);
    const double maximum = placed.max_damage;
    const double bounded = scaled < 0 ? 0.0 : (scaled > maximum ? maximum : scaled);
    unit->health = static_cast<int16_t>(static_cast<uint32_t>(bounded));
}

} // namespace

void sim_start_scenario(
    ScenarioScript& cart, uint32_t& minstd_state, const ScenarioStartHooks& hooks
) {
    const auto& script = hooks.script;
    auto& env = *required(script.units, "scenario unit environment");
    auto& game = *required(env.game, "scenario game");
    const int32_t kind =
        oa::data::mission_bind::campaign_kind(required(env.mission, "scenario mission"));
    if (kind == scenario_skirmish) {
        if (hooks.test_multiscript == 0)
            return;
        assign_scenario_starts(game, hooks.preferred_start);
    } else if (kind != scenario_multiplayer) {
        return;
    }

    map::CellPoint remembered{};
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        if (!scenario_playing(script, game, i))
            continue;
        const auto& player = game.players[i];
        map::CellPoint point{};
        if (sim_marker_point(hooks.markers, point, player.roster_flag) == 0) {
            point.x = scattered_coordinate(minstd_state, game.map_pixels_x);
            point.z = scattered_coordinate(minstd_state, game.map_pixels_y);
        }
        if (player.status == local_status)
            remembered = point;
        for (auto& type : cart.types.first(cart.type_count))
            type.type_index = static_cast<uint16_t>(
                required(script.type_id, "scenario type")(script.context, type.name)
            );
        for (const auto& row : cart.units.first(cart.unit_count)) {
            if (player.roster_flag == row.seat)
                place_scenario_row(row, player, cart, env, hooks);
        }
    }
    cart.unit_count = 0;
    cart.units_ready = false;

    const bool open = (scenario_player_info(script, game, game.local_seat).flags_hi &
                       OA_KINGDOMS_INFO_HI_OPEN) != 0;
    if (open) {
        auto& settings = *required(env.settings, "scenario settings");
        settings.mapping_on = 0;
        settings.los_on = 0;
        auto* last = env.unit_count > 0 ? env.units + (env.unit_count - 1) : nullptr;
        visibility::refill_sight(
            game,
            settings,
            env.units,
            last,
            *required(script.sight_buffers, "scenario sight buffers"),
            *required(env.sight_queue, "scenario sight queue"),
            *required(env.sight, "scenario sight calls")
        );
    }
    const float map_x = game.map_x;
    const float map_y = game.map_y;
    const int32_t half_x = std::bit_cast<int32_t>(map_x) / 2;
    const int32_t half_y = std::bit_cast<int32_t>(map_y) / 2;
    const int32_t x = open ? half_x : (remembered.x >> scenario_fraction_bits) - half_x;
    const int32_t y = open ? half_y : (remembered.z >> scenario_fraction_bits) - half_y;
    const auto origin = open ? map_script::ViewOrigin::half_window : map_script::ViewOrigin::start;
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        if (!scenario_playing(script, game, i))
            continue;
        const auto& player = game.players[i];
        if (player.status == local_status)
            required(script.set_view, "scenario view")(script.context, x, y, 0, origin);
        const uint8_t side = scenario_player_info(script, game, player.index).side;
        map::load_areas(
            cart.path,
            player.roster_flag,
            player.index,
            side,
            game,
            cart.areas,
            cart.area_count,
            cart.files
        );
    }
    cart.starting = true;
    required(hooks.run_rules, "scenario rules")(hooks.context, cart);
    cart.starting = false;
    required(script.finish_starts, "scenario finish")(
        script.context, scenario_finish_first, scenario_finish_second
    );
}

void sim_close_map_script(ActiveMapScript& active, const ScriptLifetimeHooks& hooks) {
    if (active.kind == MapScriptKind::scenario)
        sim_close_scenario_script(active.cart);
    else if (active.kind == MapScriptKind::cob)
        required(hooks.destroy_owner, "destroy map script")(hooks.context, active.holder.script);
    active.kind = MapScriptKind::none;
    if (active.image != nullptr) {
        required(hooks.release_image, "release map image")(hooks.context, *active.image);
        active.image = nullptr;
    }
}

namespace {

/// Sets both alliance marks from one seat towards another.
void ally_campaign_seat(KingdomsPlayer& seat, uint8_t other) {
    constexpr uint8_t allied = 1;
    seat.allied[other] = allied;
    core::phases::second_alliance_row(seat).allied[other] = allied;
}

/// Assigns the human and any computer players named by the mission.
void assign_campaign_seats(
    KingdomsGame& game, const ScriptSchema& schema, const ScriptLifetimeHooks& hooks
) {
    constexpr uint8_t human = 1;
    constexpr uint8_t computer = 2;
    constexpr int8_t default_side = -1;
    constexpr uint8_t friendly_to_all = 0;
    constexpr uint8_t friendly_to_local = 1;
    const auto init = required(hooks.init_seat, "net_init_named_seat");
    const ScenarioSeat local = schema.seats[0];
    init(hooks.context, 0, human, local.present ? local.side : default_side, nullptr);
    if (local.colour >= 0) {
        required(hooks.player_info, "local player info")(hooks.context, game.players[0]).colour =
            static_cast<uint8_t>(local.colour);
    }
    game.player_count = 1;
    bool opponent = false;
    for (uint8_t index = 1; index < OA_KINGDOMS_PLAYER_COUNT; ++index) {
        const ScenarioSeat seat = schema.seats[index];
        if (!seat.present)
            continue;
        opponent = true;
        ++game.player_count;
        init(hooks.context, index, computer, seat.side, nullptr);
        KingdomsPlayer& player = game.players[index];
        if (seat.alliance == friendly_to_all) {
            for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i)
                ally_campaign_seat(game.players[i], index);
        } else if (seat.alliance == friendly_to_local) {
            ally_campaign_seat(game.players[0], index);
            ally_campaign_seat(player, 0);
        }
        player.units_live = seat.units_live;
        required(hooks.player_info, "computer player info")(hooks.context, player).colour =
            seat.colour < 0 ? index : static_cast<uint8_t>(seat.colour);
    }
    if (!opponent) {
        init(hooks.context, 1, computer, default_side, nullptr);
        ++game.player_count;
    }
}

} // namespace

void sim_open_map_script(
    ActiveMapScript& active,
    KingdomsGame& game,
    core::pool::GodSchedule& gods,
    const ScriptSchema& schema,
    uint8_t disabled,
    uint8_t test_multiscript,
    const ScriptLifetimeHooks& hooks
) {
    constexpr int32_t campaign = 1;
    constexpr int32_t skirmish = 2;
    constexpr int32_t multiplayer = 3;
    sim_close_map_script(active, hooks);
    const auto header = schema.header;
    const int32_t kind = oa::data::mission_bind::campaign_kind(&header);
    const bool testing = test_multiscript && kind == skirmish;
    if (testing)
        disabled = 0;

    if (schema.crt[0] && !disabled && schema.scenario && (testing || kind == multiplayer) &&
        required(hooks.file_length, "scenario length")(hooks.context, schema.crt) > 0) {
        sim_open_scenario_script(active.cart, schema.crt);
        active.kind = MapScriptKind::scenario;
        gods.second = 0;
    } else {
        const char* path = schema.cob[0] ? schema.cob : nullptr;
        if (!disabled && kind != skirmish &&
            required(hooks.file_length, "map script length")(hooks.context, path) != 0) {
            auto decoded = script::program::cob_load_script_blob(
                required(hooks.file_bytes, "map script bytes")(hooks.context, path)
            );
            if (decoded.ok()) {
                active.image = &required(hooks.register_image, "register map image")(
                    hooks.context, std::move(*decoded.value)
                );
            }
        }
        if (active.image) {
            map_script::sim_create_map_script(active.holder, active.image, hooks.owner);
            active.kind = MapScriptKind::cob;
            gods.second = 0;
        } else {
            active.kind = MapScriptKind::plain;
            active.holder.loaded = 0;
        }
    }

    std::memset(gods.placed, 0, sizeof(gods.placed));
    if (kind == campaign)
        assign_campaign_seats(game, schema, hooks);
    if (game.mission_script) {
        if (active.kind == MapScriptKind::cob) {
            auto& bank =
                required(hooks.saved_bank, "saved map script")(hooks.context, game.mission_script);
            map_script::sim_load_map_script(active.holder, &bank, hooks.owner);
        } else if (active.kind == MapScriptKind::scenario) {
            active.cart.loaded = 1;
        } else {
            active.holder.loaded = 1;
        }
    }
}

} // namespace oa::kingdoms::sim::scenario
