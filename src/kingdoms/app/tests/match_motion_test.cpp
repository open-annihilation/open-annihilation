// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_motion.hpp"
#include "skirmish.hpp"

#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <memory>

namespace {
using namespace oa::kingdoms;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/match_motion_test.txt"};

enum SkirmishDefaultsBuffer : int8_t { skirmish_defaults_rules };

struct SkirmishDefaultsCase {
    oa::test::Ref settings{};
    /// Index into skirmish_defaults_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& skirmish_defaults_cases = reference_file.cases<SkirmishDefaultsCase, 1>("skirmish_defaults");
inline const auto& skirmish_defaults_changes = reference_file.changes<10>("skirmish_defaults");


enum InterfaceDefaultsBuffer : int8_t { interface_defaults_settings };

struct InterfaceDefaultsCase {
    const char* name{};
    oa::test::Ref self{};
    /// Index into interface_defaults_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& interface_defaults_cases = reference_file.cases<InterfaceDefaultsCase, 1>("interface_defaults");
inline const auto& interface_defaults_changes = reference_file.changes<20>("interface_defaults");

enum PlainMapTickBuffer : int8_t { plain_map_tick_holder };

struct PlainMapTickCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t holder_ready{};
};

inline const auto& plain_map_tick_cases = reference_file.cases<PlainMapTickCase, 2>("plain_map_tick");

// clang-format on

// clang-format off
enum PlainSweepBuffer : int8_t { plain_sweep_holder };

struct PlainSweepCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t holder_ready{};
    uint8_t result{};
};

inline const auto& plain_sweep_cases = reference_file.cases<PlainSweepCase, 2>("plain_sweep");

// clang-format on

// clang-format off
enum MapFrameBuffer : int8_t { map_frame_holder, map_frame_machine };

struct MapFrameCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t holder_loaded{};
    oa::test::Ref holder_owner{};
    /// Index into map_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MapFrameCalled : uint8_t { map_frame_calls_advance };

inline const auto& map_frame_cases = reference_file.cases<MapFrameCase, 2>("map_frame");
inline const auto& map_frame_calls = reference_file.calls<MapFrameCalled, 2, 2>("map_frame");

// clang-format on

/// Check both frame handlers and the defeat policy they share.
void check_map_tick() {
    using Kind = sim::scenario::MapScriptKind;
    namespace vm = oa::sim::script_vm;
    sim::scenario::ActiveMapScript script{};
    for (const auto& row : plain_sweep_cases) {
        for (auto kind : {Kind::plain, Kind::cob}) {
            script.kind = kind;
            script.holder.loaded = row.holder_ready;
            OA_CHECK(app::skirmish_map_sweep(script) == row.result);
            OA_CHECK(script.holder.loaded == row.holder_ready);
        }
    }
    for (const auto& row : map_frame_cases) {
        script.kind = Kind::cob;
        script.holder.loaded = row.holder_loaded;
        constexpr uint32_t code[]{
            vm::opcode::push_constant, 1000, vm::opcode::sleep, vm::opcode::return_
        };
        constexpr uint32_t entries[]{0};
        vm::Vm machine(vm::Program{code, entries});
        OA_CHECK(machine.start(0).ok() && machine.tick(0).ok());
        const auto before = machine.context(0).sleep_remaining;
        const auto& call = map_frame_calls[row.first_call];
        OA_CHECK(
            row.call_count == 1 && call.called == map_frame_calls_advance &&
            call.argument_count == 2
        );
        OA_CHECK(call.arguments[0].buffer == row.holder_owner.buffer);
        OA_CHECK(app::tick_skirmish_map(script, &machine));
        OA_CHECK(machine.context(0).sleep_remaining == before - call.arguments[1].offset);
        OA_CHECK(script.holder.loaded == row.holder_loaded);
    }
    for (const auto& row : plain_map_tick_cases) {
        script.kind = Kind::plain;
        script.holder.loaded = row.holder_ready;
        OA_CHECK(app::tick_skirmish_map(script, nullptr));
        OA_CHECK(script.holder.loaded == row.holder_ready);
    }
    for (const auto kind : {Kind::none, Kind::cob, Kind::scenario}) {
        script.kind = kind;
        OA_CHECK(!app::tick_skirmish_map(script, nullptr));
    }
}

/// Verify the bytes reset by the interface and the two words it leaves alone.
void check_options() {
    using Options = ui::frontend::messages::InterfaceSettings;
    using Bytes = std::array<uint8_t, sizeof(Options)>;
    for (const auto& row : interface_defaults_cases) {
        Bytes expected{};
        expected.fill(0xa5);
        auto options = std::bit_cast<Options>(expected);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = interface_defaults_changes[row.first_change + i];
            expected.at(change.offset) = change.value;
        }
        app::reset_skirmish_interface(options);
        OA_CHECK(std::bit_cast<Bytes>(options) == expected);
    }
}

/// Check the room rules after applying the favourite limit and disabling map scripts.
void check_skirmish_settings() {
    using Bytes = std::array<uint8_t, sizeof(KingdomsMatchSettings)>;
    for (const auto& row : skirmish_defaults_cases) {
        Bytes defaults{};
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = skirmish_defaults_changes[row.first_change + i];
            defaults.at(change.offset) = change.value;
        }
        auto expected = std::bit_cast<KingdomsMatchSettings>(defaults);
        expected.unit_modulus = expected.favorite_units;
        expected.disable_map_script = 1;
        OA_CHECK(std::bit_cast<Bytes>(app::skirmish_settings()) == std::bit_cast<Bytes>(expected));
    }
}

/// A total count of two would accept both units in the same seat.
void check_start_windows() {
    KingdomsUnit slots[5]{};
    KingdomsPlayer seat{};
    seat.occupied = 1;
    seat.index = 1;
    seat.units_begin = 3;
    seat.units_end = 4;
    for (const auto i : std::array<uint16_t, 3>{1, 2, 4}) {
        slots[i].flags = OA_KINGDOMS_UNIT_ALIVE;
        slots[i].type_index = 59;
        slots[i].seat_byte = 1;
        slots[i].slot_index = i;
        slots[i].health = 16000;
    }
    auto& commander = slots[4];
    OA_CHECK(app::has_live_commander(seat, slots, 59));
    OA_CHECK(!app::has_live_commander(seat, slots, 14));
    commander.health = 0;
    OA_CHECK(!app::has_live_commander(seat, slots, 59));
    commander.health = 1;
    commander.flags = 0;
    OA_CHECK(!app::has_live_commander(seat, slots, 59));
    commander.flags = OA_KINGDOMS_UNIT_ALIVE;
    commander.seat_byte = 0;
    OA_CHECK(!app::has_live_commander(seat, slots, 59));
    commander.seat_byte = 1;
    commander.slot_index = 2;
    OA_CHECK(!app::has_live_commander(seat, slots, 59));
    commander.slot_index = 4;
    seat.units_end = 5;
    OA_CHECK(!app::has_live_commander(seat, slots, 59));
}

/// Two single-unit windows use different paths even when the free list runs backwards.
void check_routes() {
    auto game = std::make_unique<KingdomsGame>();
    KingdomsUnit units[4]{};
    KingdomsUnitDef types[2]{};
    sim::movement::Motion motions[2]{};
    sim::movement::Navigator paths[2]{};
    int32_t ids[] = {1, 2};
    sim::core::units::UnitEnv env{};
    env.game = game.get();
    env.units = units;
    env.unit_count = 4;
    env.defs = types;
    env.def_count = 2;
    env.motion = {motions, ids, 2, 2, paths};
    std::array<app::MatchFormations::Squads, OA_KINGDOMS_PLAYER_COUNT> membership{};
    sim::orders::KingdomsOrder head[2]{};
    uint8_t used[] = {0, 1};
    sim::orders::OrderStore orders{head, used, 2, 1};
    head[1].marks = 0x02000000;
    app::MatchFormations formations{env, membership, orders};
    for (uint8_t i = 0; i < 2; ++i) {
        auto& player = game->players[i];
        player.index = i;
        player.status = static_cast<uint8_t>(1 + i);
        player.occupied = 1;
        player.squads = static_cast<oa_ref32>(1 + i * sizeof(membership[0]));
        player.units_begin = player.units_end = 1u + 2u * i;
        membership[i][1].formation = 1;
        auto& unit = units[player.units_begin];
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        unit.def = 1;
        unit.seat = 1u + i;
        unit.squad_index = 1;
        sim::core::units::attach_unit_motion(env, unit);
    }
    OA_CHECK(units[1].motion == 2 && units[3].motion == 1);
    OA_CHECK(motions[0].navigator == 1 && motions[1].navigator == 2);
    OA_CHECK(paths[0].unit == 3 && paths[1].unit == 1);
    units[1].node_list = 1;
    formations.scan();
    OA_CHECK(
        (paths[0].flags & sim::movement::path_mark_held) == 0 &&
        (paths[1].flags & sim::movement::path_mark_held) != 0
    );
    OA_CHECK(membership[0][1].occupied && membership[1][1].occupied);
    units[1].node_list = 0;
    units[3].node_list = 1;
    formations.scan();
    OA_CHECK(
        (paths[0].flags & sim::movement::path_mark_held) != 0 &&
        (paths[1].flags & sim::movement::path_mark_held) == 0
    );
    units[1].flags = 0;
    formations.scan();
    OA_CHECK(!membership[0][1].occupied && membership[1][1].occupied);
}

// clang-format off
enum SquadRouteBuffer : int8_t { squad_route_game, squad_route_table, squad_route_units, squad_route_defs, squad_route_motions, squad_route_orders, squad_route_paths };

struct SquadRouteCase {
    const char* name{};
    uint8_t game_send{};
    int32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    int32_t table_watch_first{};
    int16_t units_size0[2]{};
    int32_t units_slot0{};
    uint32_t units_flags0{};
    uint32_t defs_traits0{};
    uint32_t orders_marks0{};
    uint8_t paths_flags0{};
    oa::test::Ref match{};
    /// Index into squad_route_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& squad_route_cases = reference_file.cases<SquadRouteCase, 4>("squad_route");
inline const auto& squad_route_changes = reference_file.changes<23>("squad_route");

// clang-format on

/// Scans a held unit through the match's actual motion pools. All four contribute
/// to the roster, but only the local ground path carries formation marks.
void check_squad_routes() {
    for (const auto& c : squad_route_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->send_enable = c.game_send;
        auto& seat = game->players[c.game_index];
        seat.index = c.game_index;
        seat.occupied = c.game_occupied;
        seat.status = c.game_status;
        seat.units_begin = seat.units_end = 1;
        std::array<app::MatchFormations::Squads, OA_KINGDOMS_PLAYER_COUNT> membership{};
        auto& table = membership.at(c.game_index);
        seat.squads = static_cast<oa_ref32>(1 + c.game_index * sizeof(table));
        table[1].formation = c.table_watch_first;

        KingdomsUnit units[2]{};
        auto& unit = units[1];
        unit.seat = c.game_index + 1u;
        unit.def = 1;
        unit.flags = c.units_flags0;
        unit.squad_index = static_cast<uint32_t>(c.units_slot0);
        unit.footprint_x = c.units_size0[0];
        unit.footprint_z = c.units_size0[1];
        KingdomsUnitDef types[2]{};
        types[1].trait_flags = c.defs_traits0;
        sim::movement::Motion motions[1]{};
        sim::movement::Navigator paths[1]{};
        sim::movement::RemotePath remote[1]{};
        sim::movement::LocalFlyer local_air[1]{};
        sim::movement::RemoteFlyer remote_air[1]{};
        int32_t ids[] = {1};
        sim::core::units::UnitEnv env{};
        env.game = game.get();
        env.units = units;
        env.unit_count = 2;
        env.defs = types;
        env.def_count = 2;
        env.motion = {motions, ids, 1, 1, paths, remote, local_air, remote_air};
        sim::core::units::attach_unit_motion(env, unit);
        paths[0].flags = c.paths_flags0;
        sim::orders::KingdomsOrder head[2]{};
        uint8_t used[] = {0, 1};
        sim::orders::OrderStore orders{head, used, 2, 1};
        head[1].marks = c.orders_marks0;
        unit.node_list = 1;

        const auto bytes = [](const auto& record) {
            return std::bit_cast<std::array<uint8_t, sizeof(record)>>(record);
        };
        auto expected = bytes(table);
        auto waypoint = bytes(paths);
        sim::movement::Navigator* marked = nullptr;
        const auto ground = bytes(remote);
        const auto local = bytes(local_air);
        const auto peer = bytes(remote_air);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = squad_route_changes[c.first_change + i];
            if (change.buffer == squad_route_table)
                expected.at(change.offset) = change.value;
            else {
                OA_CHECK(change.buffer == squad_route_paths);
                marked = &paths[0];
                waypoint.at(change.offset) = change.value;
            }
        }
        app::MatchFormations formations{env, membership, orders};
        OA_CHECK(formations.waypoint(motions[0].navigator) == marked);
        formations.scan();
        OA_CHECK(bytes(table) == expected);
        OA_CHECK(bytes(paths) == waypoint);
        OA_CHECK(bytes(remote) == ground);
        OA_CHECK(bytes(local_air) == local);
        OA_CHECK(bytes(remote_air) == peer);
    }
}
} // namespace

int main() {
    check_map_tick();
    check_options();
    check_skirmish_settings();
    check_start_windows();
    check_routes();
    check_squad_routes();
    return oa::test::check_exit_status();
}
