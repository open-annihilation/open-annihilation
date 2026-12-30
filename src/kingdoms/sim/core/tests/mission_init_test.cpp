// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission startup, its load progress and the order of the match services.
#include "mission_fixture.hpp"
#include "oa/kingdoms/sim/core.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/core/tests/cases/mission_init_test.txt"
};

enum StartupBuffer : int8_t { startup_game, startup_holder, startup_settings, startup_mission };

struct StartupCase {
    oa::test::Ref game_mission{};
    uint32_t game_command{};
    uint16_t game_link{};
    uint32_t game_tick{};
    oa::test::Ref holder_settings{};
    uint8_t settings_disable{};
    int32_t mission_kind{};
    oa::test::Ref match{};
    oa::test::Ref options{};
    /// Index into startup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into startup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StartupCalled : uint8_t {
    startup_calls_ring,
    startup_calls_script,
    startup_calls_textures,
    startup_calls_features,
    startup_calls_enable,
    startup_calls_samples,
    startup_calls_emitters,
    startup_calls_seats,
    startup_calls_effects,
    startup_calls_explosions,
    startup_calls_sounds,
    startup_calls_shots,
    startup_calls_terrain,
    startup_calls_camera,
    startup_calls_movement,
    startup_calls_pool,
    startup_calls_wrecks,
    startup_calls_close,
    startup_calls_paths,
    startup_calls_wind,
    startup_calls_points,
    startup_calls_clock,
    startup_calls_speed,
    startup_calls_radar,
    startup_calls_blips,
    startup_calls_resources,
    startup_calls_alliances,
    startup_calls_search,
    startup_calls_manager,
    startup_calls_commands,
    startup_calls_startup
};

using StartupCall = oa::test::Call<StartupCalled, 2>;

inline const auto& startup_cases = reference_file.cases<StartupCase, 6>("startup");
inline const auto& startup_changes = reference_file.changes<478>("startup");
inline const auto& startup_calls = reference_file.calls<StartupCalled, 2, 198>("startup");

using namespace oa::kingdoms;
namespace tick = oa::kingdoms::sim::core::tick;

struct Run {
    const StartupCase& input;
    KingdomsGame game{};
    tick::EffectSlot radar{};
    uint32_t index{};
};

Run* current{};

const StartupCall& observe(StartupCalled called, uint8_t progress = 100) {
    auto& run = *current;
    if (run.index >= run.input.call_count) {
        OA_CHECK(false);
        return startup_calls[0];
    }
    const auto& call = startup_calls[run.input.first_call + run.index++];
    OA_CHECK(call.called == called);
    OA_CHECK(run.game.load_percent == progress);
    OA_CHECK(run.game.sim_tick == (called >= startup_calls_speed ? 0u : run.input.game_tick));
    return call;
}

template <StartupCalled operation, uint8_t progress = 100>
void service(void* context) {
    OA_CHECK(context == current);
    observe(operation, progress);
}

void camera(KingdomsGame& game) noexcept {
    OA_CHECK(&game == &current->game);
    observe(startup_calls_camera);
}

int32_t milliseconds(void* context) {
    OA_CHECK(context == current);
    const auto& game = current->game;
    const uint32_t refs[] = {game.temp_xform_pts, game.temp_projected_pts, game.assem_pts};
    const int sizes[] = {2400, 1600, 160};
    for (size_t i = 0; i < 3; ++i) {
        const auto& allocation = observe(startup_calls_points);
        OA_CHECK(allocation.argument_count == 2);
        OA_CHECK(allocation.arguments[0].buffer == -3);
        OA_CHECK(allocation.arguments[1].offset == sizes[i]);
        OA_CHECK(refs[i] == allocation.result.offset);
    }
    return static_cast<int32_t>(observe(startup_calls_clock).result.offset);
}

void replay(const StartupCase& input) {
    Run run{input};
    current = &run;
    auto& game = run.game;
    std::memset(&game, 0xa5, sizeof game);
    game.command_flags = input.game_command;
    game.link_flags = input.game_link;
    game.sim_tick = input.game_tick;
    game.mission = 1;
    auto expected = game;
    for (uint32_t i = 0; i < input.change_count; ++i) {
        const auto& change = startup_changes[input.first_change + i];
        OA_CHECK(change.buffer == startup_game);
        OA_CHECK(change.offset < sizeof expected);
        if (change.offset < sizeof expected)
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }

    auto fixture = std::make_unique<tick::MissionFixture>(game, camera);
    auto& setup = fixture->setup;
    fixture->schema.header.kind = input.mission_kind;
    setup.test_multiscript = 7;
    for (uint32_t i = 0; i < input.call_count; ++i) {
        const auto& call = startup_calls[input.first_call + i];
        if (call.called == startup_calls_points) {
            setup.point_base = static_cast<uint32_t>(call.result.offset);
            break;
        }
    }
    auto& h = setup.services;
    h.context = &run;
    h.clear_messages = service<startup_calls_ring, 165>;
    h.load_textures = service<startup_calls_textures, 165>;
    h.open_features = service<startup_calls_features, 1>;
    h.latch_samples = service<startup_calls_samples, 5>;
    h.create_emitters = service<startup_calls_emitters, 10>;
    h.clear_effects = service<startup_calls_effects, 10>;
    h.load_explosions = service<startup_calls_explosions, 15>;
    h.load_sounds = service<startup_calls_sounds, 20>;
    h.load_terrain = service<startup_calls_terrain>;
    h.load_movement = service<startup_calls_movement>;
    h.close_features = service<startup_calls_close>;
    h.load_blips = [](void* c, tick::EffectSlot& slot) {
        OA_CHECK(&slot == &current->radar);
        service<startup_calls_blips>(c);
    };
    h.create_search = service<startup_calls_search>;
    h.create_manager = service<startup_calls_manager>;
    h.register_commands = service<startup_calls_commands>;
    h.register_startup = service<startup_calls_startup>;
    tick::TickHooks hooks{};
    hooks.context = &run;
    hooks.milliseconds = milliseconds;
    hooks.effect_slot = [](void* c) {
        service<startup_calls_radar>(c);
        return &current->radar;
    };
    KingdomsMatchSettings settings{};
    settings.disable_map_script = input.settings_disable;
    settings.unit_modulus = 150;
    sim::core::units::UnitEnv units{};
    units.game = &game;
    data::defs_movement::MovementClass classes[32]{};
    sim::movement::PathGridHooks path{};
    tick::MatchClock clock{};
    tick::MatchStartArgs start{};
    start.units = &units;
    start.settings = &settings;
    start.mission = &setup;
    start.path_hooks = &path;
    start.classes = classes;
    tick::core_init_mission_state(game, clock, start, hooks);
    OA_CHECK(run.index == input.call_count);
    OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    current = nullptr;
}
} // namespace

// This executable isolates startup's own writes. The match clock test runs
// the same path with the simulation libraries and their real stores.
namespace oa::kingdoms::sim {
[[noreturn]] void core::not_implemented(std::string_view name) noexcept {
    std::fprintf(
        stderr, "Unexpected missing service %.*s\n", static_cast<int>(name.size()), name.data()
    );
    std::abort();
}

void orders::sim_init_seat_grids(
    KingdomsPlayer&, const KingdomsGame&, uint8_t*, uint32_t, const SeatGridHooks&
) {
    OA_CHECK(false);
}

void scenario::sim_open_map_script(
    ActiveMapScript&,
    KingdomsGame& game,
    core::pool::GodSchedule&,
    const ScriptSchema&,
    uint8_t disabled,
    uint8_t testing,
    const ScriptLifetimeHooks&
) {
    const auto& call = observe(startup_calls_script, 165);
    OA_CHECK(call.argument_count == 1);
    OA_CHECK(disabled == static_cast<uint8_t>(call.arguments[0].offset));
    OA_CHECK(testing == 7);
    OA_CHECK(game.order_mode == 1 && game.order_def == 0);
    OA_CHECK(game.hover_unit == 0 && game.hover_feature == 65535);
}

void combat::sim_enable_meteors(uint32_t&) noexcept {
    observe(startup_calls_enable, 5);
}

void scenario::mission_state::sim_alloc_seat_objects(KingdomsGame&, SeatStore&) noexcept {
    observe(startup_calls_seats, 10);
}

void combat::sim_alloc_weapon_array(ShotPool&) {
    observe(startup_calls_shots, 80);
}

void core::pool::sim_allocate_unit_pool(
    units::UnitEnv& env, int32_t each, const PoolStorage&, const SeatOrderHooks&
) {
    OA_CHECK(env.game == &current->game && each == 150);
    observe(startup_calls_pool);
}

void features::sim_link_feature_wrecks(
    FeatureTable& table, uint8_t& percent, std::span<uint16_t>, const FeatureWreckHooks&
) noexcept {
    OA_CHECK(&table.game == &current->game && percent == 165);
    observe(startup_calls_wrecks);
}

void movement::sim_build_class_paths(
    KingdomsGame&,
    std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count>,
    PathShoreList&,
    PathShoreList&,
    const PathGridHooks&
) {
    observe(startup_calls_paths);
}

void core::tick::sim_step_wind(KingdomsGame& game, MatchClock&) noexcept {
    observe(startup_calls_wind);
    OA_CHECK(game.wind_strength_divisor == 5000 && game.wind_next == 0);
}

void core::commands::sim_snap_game_speed(GameSpeed&, KingdomsGame&, int32_t kind) noexcept {
    OA_CHECK(kind == current->input.mission_kind);
    observe(startup_calls_speed);
}

void economy::pool::sim_alloc_seat_resources(
    KingdomsGame&,
    SeatPools,
    const SightGrids&,
    const orders::SeatGridHooks&,
    const ai::profile::ProfileHooks&,
    decltype(orders::sim_init_seat_grids)& grids
) {
    OA_CHECK(&grids == &orders::sim_init_seat_grids);
    observe(startup_calls_resources);
}

void core::remote::sim_mark_allied_team_bytes(KingdomsGame&, const AlliedHooks&) noexcept {
    observe(startup_calls_alliances);
}
} // namespace oa::kingdoms::sim

int main() {
    for (const auto& input : startup_cases)
        replay(input);
    return oa::test::check_exit_status();
}
