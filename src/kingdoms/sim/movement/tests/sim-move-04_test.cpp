// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Class grids, motion flags, and one carried or ground step.

#include "oa/kingdoms/sim/movement/class_motion.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace map = oa::kingdoms::sim::map;

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::movement::ClassGrid;
using oa::kingdoms::sim::movement::ClassMotionHooks;
using oa::kingdoms::sim::movement::ClassPassability;
using oa::kingdoms::sim::movement::GroundHooks;
using oa::kingdoms::sim::movement::LiveNavigator;
using oa::kingdoms::sim::movement::LocalFlyer;
using oa::kingdoms::sim::movement::Motion;
using oa::kingdoms::sim::movement::Navigator;
using oa::kingdoms::sim::movement::NavigatorHooks;
using oa::kingdoms::sim::movement::NavigatorOffer;
using oa::kingdoms::sim::movement::PiecePose;
using oa::kingdoms::sim::movement::RemoteFlyer;
using oa::kingdoms::sim::movement::RemotePath;
using oa::kingdoms::sim::movement::UnitLinks;
using oa::kingdoms::sim::movement::UnitWindow;
using oa::kingdoms::sim::movement::navigator_kind_local_vtol;
using oa::kingdoms::sim::movement::navigator_kind_remote_vtol;
using oa::kingdoms::sim::script::calls::ScriptCallHooks;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::data::defs_movement::MovementTable;

int g_sent_kind = -1;
int g_sent_active = -1;
int g_sends = 0;
int g_move_band = -1;
int g_move_calls = 0;
std::array<int32_t, 7> g_rate_args{};
int g_orders = 0;
int g_steers = 0;
int g_sfx = 0;
Motion* g_mode_motion = nullptr;
int g_steps = 0;
int g_queries = 0;
int g_pieces = 0;
int g_poses = 0;
int g_stamps = 0;
int g_retargets = 0;
uint32_t g_link_word = 0;
std::vector<int32_t> g_phases;
int32_t g_piece[3] = {};
PiecePose g_pose{};

void reset_counts() {
    g_sent_kind = -1;
    g_sent_active = -1;
    g_sends = 0;
    g_move_band = -1;
    g_move_calls = 0;
    g_rate_args.fill(-1);
    g_orders = 0;
    g_steers = 0;
    g_sfx = 0;
    g_steps = 0;
    g_queries = 0;
    g_pieces = 0;
    g_poses = 0;
    g_stamps = 0;
    g_retargets = 0;
    g_phases.clear();
}

void on_send(void*, KingdomsUnit&, int32_t kind, int32_t active) {
    ++g_sends;
    g_sent_kind = kind;
    g_sent_active = active;
    if (g_mode_motion != nullptr) {
        g_mode_motion->flags = 0x1004;
    }
}

int32_t on_start(
    void*,
    uint32_t,
    const char* name,
    uint32_t callback,
    int32_t arg1,
    int32_t arg2,
    int32_t band,
    int32_t arg4,
    int32_t arg5,
    int32_t arg6
) {
    if (name != nullptr && std::strcmp(name, "MoveRate") == 0) {
        ++g_move_calls;
        g_move_band = band;
        g_rate_args = {static_cast<int32_t>(callback), arg1, arg2, band, arg4, arg5, arg6};
    }
    if (name != nullptr && std::strcmp(name, "setSFXoccupy") == 0) {
        ++g_sfx;
    }
    return 1;
}

int32_t on_goal(void*, const LiveNavigator&) {
    ++g_steers;
    return 0;
}

int32_t on_terrain(void*, const LiveNavigator&) {
    return 0;
}

void on_phase(void*, KingdomsGame&, int32_t phase) {
    g_phases.push_back(phase);
}

void on_step(void*, void*) {
    ++g_steps;
}

uint32_t on_query(void*, void*) {
    ++g_queries;
    return 0;
}

uint32_t on_query_due(void*, void*) {
    ++g_queries;
    return 1;
}

void on_orders(void*, Motion&, KingdomsUnit&) {
    ++g_orders;
}

map::CellPoint* on_piece(void*, map::CellPoint* out, const KingdomsUnit&, int32_t) {
    ++g_pieces;
    out->x = g_piece[0];
    out->y = g_piece[1];
    out->z = g_piece[2];
    return out;
}

PiecePose* on_pose(void*, PiecePose* out, const KingdomsUnit&, int32_t) {
    ++g_poses;
    *out = g_pose;
    return out;
}

void on_stamp_grids(void*, KingdomsUnit&) {
    ++g_stamps;
}

void on_retarget(void*, KingdomsUnit&, uint32_t) {
    ++g_retargets;
}

uint32_t* on_grid_link(void*, KingdomsUnit&) {
    return &g_link_word;
}

float bits_to_float(uint32_t bits) {
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

uint32_t cell_nibble(const std::vector<uint32_t>& words, int32_t width, int column, int row) {
    const int32_t index = width * (row >> 3) + column;
    const uint32_t word = words[static_cast<std::size_t>(index)];
    return (word >> ((static_cast<uint32_t>(row) & 7u) * 4u)) & 7u;
}

void bind_ground(ClassMotionHooks& hooks, GroundHooks& ground, ScriptCallHooks& scripts) {
    hooks.accumulate_phase = on_phase;
    hooks.navigator_step = on_step;
    hooks.navigator_query = on_query;
    hooks.orders_when_due = on_orders;
    hooks.send_activity = on_send;
    ground.goal_present = on_goal;
    ground.terrain_enabled = on_terrain;
    scripts.start_named_script = on_start;
}

void bind_carry(ClassMotionHooks& hooks, map::FootprintHooks& footprint) {
    hooks.piece_world_position = on_piece;
    hooks.piece_orientation = on_pose;
    footprint.grid_link = on_grid_link;
    footprint.stamp_class_grids = on_stamp_grids;
    footprint.retarget_grid_link = on_retarget;
}

UnitLinks links_of(const KingdomsUnitDef* def, const KingdomsPlayer* seat, const Motion* motion) {
    UnitLinks links{};
    links.definition = def;
    links.seat = seat;
    links.motion = motion;
    return links;
}

uint32_t pack(int x, int z) {
    return static_cast<uint32_t>(static_cast<uint16_t>(x)) |
           (static_cast<uint32_t>(static_cast<uint16_t>(z)) << 16);
}

void store_kept(MovementClass& move_class, int index, int32_t value) {
    std::memcpy(move_class.kept + static_cast<std::size_t>(index) * 4u, &value, sizeof value);
}

int32_t load_kept(const MovementClass& move_class, int index) {
    int32_t value = 0;
    std::memcpy(&value, move_class.kept + static_cast<std::size_t>(index) * 4u, sizeof value);
    return value;
}

uint32_t load_carried(const MovementClass& move_class, int offset) {
    uint32_t value = 0;
    std::memcpy(&value, move_class.carried + offset, sizeof value);
    return value;
}

#ifndef _WIN32
Motion g_motion{};
KingdomsUnit g_unit{};
KingdomsUnitDef g_def{};

void call_missing_carrier_motion() {
    ClassMotionHooks hooks{};
    map::FootprintHooks footprint{};
    bind_carry(hooks, footprint);
    auto game = std::make_unique<KingdomsGame>();
    KingdomsUnit carrier{};
    carrier.motion = 1;
    g_unit.carrier = 1;
    UnitLinks links = links_of(&g_def, nullptr, &g_motion);
    links.carrier = &carrier;
    map::MapWorld world{};
    world.game = game.get();
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        g_motion, g_unit, *game, links, hooks, world, footprint
    );
}

void call_unset_send() {
    ClassMotionHooks hooks{};
    KingdomsGame game{};
    g_motion.flags = 0;
    oa::kingdoms::sim::movement::sim_set_motion_mode(
        g_motion, g_unit, game, links_of(&g_def, nullptr, nullptr), 3, hooks
    );
}

void call_stop_mode() {
    ClassMotionHooks hooks{};
    hooks.send_activity = on_send;
    KingdomsGame game{};
    g_motion.flags = 0;
    oa::kingdoms::sim::movement::sim_set_motion_mode(g_motion, g_unit, game, {}, 1, hooks);
}

void call_missing_seat() {
    NavigatorOffer offer{};
    NavigatorHooks built{};
    const UnitWindow window{};
    oa::kingdoms::sim::movement::sim_init_motion(
        g_motion, g_unit, links_of(&g_def, nullptr, nullptr), offer, window, built
    );
}

void call_short_grid() {
    std::vector<uint32_t> words(2);
    ClassGrid grid{words};
    MovementClass move_class{};
    oa::kingdoms::sim::movement::sim_alloc_class_grid(move_class, 3, 8, grid);
}

void call_missing_motion() {
    g_unit.motion = 1;
    g_unit.speed_limit = 1000;
    g_motion.along = 1;
    (void)oa::kingdoms::sim::movement::sim_speed_percent(
        g_motion, g_unit, links_of(&g_def, nullptr, nullptr)
    );
}

void call_damp() {
    KingdomsGame game{};
    const int32_t still[3] = {};
    oa::kingdoms::sim::movement::sim_damp_and_bank(g_motion, g_unit, game, {}, still);
}

void call_flyer() {
    KingdomsGame game{};
    ClassMotionHooks hooks{};
    LiveNavigator live{};
    g_motion.flags = 2;
    oa::kingdoms::sim::movement::sim_step_flyer_velocity(
        g_motion, g_unit, game, links_of(&g_def, nullptr, nullptr), live, hooks, {}
    );
}

void call_ground_block() {
    auto game = std::make_unique<KingdomsGame>();
    g_motion = {};
    g_unit = {};
    g_motion.along = 0x100000;
    ClassMotionHooks hooks{};
    map::MapWorld world{};
    map::FootprintHooks footprint{};
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        g_motion, g_unit, *game, links_of(&g_def, nullptr, &g_motion), hooks, world, footprint
    );
}

void call_missing_definition() {
    g_motion = {};
    g_unit = {};
    g_unit.motion = 1;
    g_motion.along = 1;
    Motion named{};
    (void)oa::kingdoms::sim::movement::sim_speed_percent(
        g_motion, g_unit, links_of(nullptr, nullptr, &named)
    );
}

void call_bad_nibble() {
    MovementClass move_class{};
    store_kept(move_class, 0, 4);
    store_kept(move_class, 1, 8);
    ClassGrid grid{};
    oa::kingdoms::sim::movement::sim_lower_class_rect(move_class, grid, pack(0, 0), pack(0, 0), 0);
}

void call_missing_navigator() {
    auto game = std::make_unique<KingdomsGame>();
    g_motion = {};
    g_unit = {};
    g_def = {};
    g_unit.motion = 1;
    g_unit.flags = 1;
    g_motion.flags = 1;
    g_motion.navigator = 0;
    ClassMotionHooks hooks{};
    GroundHooks ground{};
    ScriptCallHooks scripts{};
    bind_ground(hooks, ground, scripts);
    LiveNavigator live{};
    KingdomsPlayer seat{};
    map::PlotAtHooks plots{};
    map::MapWorld world{};
    map::FootprintHooks footprint{};
    oa::kingdoms::sim::movement::sim_step_motion(
        g_motion,
        g_unit,
        *game,
        links_of(&g_def, &seat, &g_motion),
        live,
        hooks,
        ground,
        scripts,
        plots,
        world,
        footprint
    );
}

void call_stamp_missing_motion() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<MovementClass, 32> classes{};
    g_unit = {};
    g_unit.motion = 1;
    const UnitWindow window{&g_unit, &g_unit};
    ClassPassability samples{};
    oa::kingdoms::sim::movement::sim_stamp_unit_on_class_grids(
        classes, g_unit, nullptr, *game, window, samples
    );
}

void call_advance_size() {
    auto game = std::make_unique<KingdomsGame>();
    MovementClass move_class{};
    ClassGrid grid{};
    g_unit = {};
    g_motion = {};
    std::vector<KingdomsUnit> units(2);
    std::vector<Motion*> view{&g_motion};
    const UnitWindow window{&g_unit, &g_unit};
    ClassPassability samples{};
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, g_unit, g_motion, units, view, *game, 1, window, samples
    );
}

void call_advance_cursor() {
    auto game = std::make_unique<KingdomsGame>();
    MovementClass move_class{};
    ClassGrid grid{};
    g_unit = {};
    g_unit.motion = 0;
    g_motion = {};
    std::vector<KingdomsUnit> units(1);
    std::vector<Motion*> view{&g_motion};
    const UnitWindow window{&g_unit, &g_unit};
    ClassPassability samples{};
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, g_unit, g_motion, units, view, *game, 0, window, samples
    );
}

void call_advance_walk_null() {
    auto game = std::make_unique<KingdomsGame>();
    MovementClass move_class{};
    ClassGrid grid{};
    g_unit = {};
    g_unit.motion = 1;
    g_motion = {};
    std::vector<KingdomsUnit> units(2);
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[1].motion = 1;
    std::vector<Motion*> view{&g_motion, nullptr};
    const UnitWindow window{&g_unit, &g_unit};
    ClassPassability samples{};
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, g_unit, g_motion, units, view, *game, 1, window, samples
    );
}

void call_advance_far_null() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 20;
    MovementClass move_class{};
    move_class.near_tick = 0;
    ClassGrid grid{};
    g_unit = {};
    g_unit.motion = 1;
    g_motion = {};
    g_motion.stamp = 100;
    std::vector<KingdomsUnit> units(2);
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE | 1;
    units[1].motion = 1;
    std::vector<Motion*> view{&g_motion, nullptr};
    const UnitWindow window{&g_unit, &g_unit};
    ClassPassability samples{};
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, g_unit, g_motion, units, view, *game, 0, window, samples
    );
}

void call_restamp_missing_motion() {
    MovementClass move_class{};
    ClassGrid grid{};
    g_unit = {};
    g_unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    g_unit.motion = 1;
    oa::kingdoms::sim::movement::sim_restamp_stale_unit(move_class, grid, &g_unit, nullptr);
}

void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

// Reference cases, generated: set pmphxnhxsw, 9 cases. Do not edit by hand.
enum SpeedPercentBuffer : int8_t {
    speed_percent_motion,
    speed_percent_unit,
    speed_percent_definition,
    speed_percent_named
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpeedPercentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpeedPercentCase {
    const char* name{};
    SpeedPercentRef motion_ref{};
    SpeedPercentRef unit_ref{};
    int32_t motion_along{};
    int32_t motion_cross{};
    int32_t motion_lateral{};
    int32_t motion_speed{};
    uint16_t motion_flags{};
    SpeedPercentRef unit_motion{};
    uint32_t unit_carrier{};
    SpeedPercentRef unit_definition{};
    int32_t unit_speed_limit{};
    uint32_t unit_flags{};
    int32_t definition_max_velocity{};
    int32_t definition_water_multiplier{};
    int32_t definition_road_multiplier{};
    int32_t definition_move_rate_1{};
    int32_t definition_move_rate_2{};
    uint16_t definition_turn_rate{};
    uint16_t definition_turn_in_place{};
    uint32_t definition_trait_flags{};
    uint16_t named_flags{};
    int32_t result{};
};

inline constexpr SpeedPercentCase speed_percent_cases[] = {
    {"review limit",
     {speed_percent_motion, 0},
     {speed_percent_unit, 0},
     196608,
     0,
     262144,
     0,
     0u,
     {speed_percent_motion, 0},
     0u,
     {speed_percent_definition, 0},
     655360,
     0u,
     1310720,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     50},
    {"carried",
     {speed_percent_motion, 0},
     {speed_percent_unit, 0},
     196608,
     0,
     0,
     0,
     0u,
     {speed_percent_motion, 0},
     1u,
     {speed_percent_definition, 0},
     655360,
     0u,
     1310720,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0},
    {"along 106",
     {speed_percent_motion, 0},
     {speed_percent_unit, 0},
     106,
     0,
     0,
     0,
     0u,
     {speed_percent_motion, 0},
     0u,
     {speed_percent_definition, 0},
     1000,
     0u,
     1,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     11},
    {"along 35",
     {speed_percent_motion, 0},
     {speed_percent_unit, 0},
     35,
     0,
     0,
     0,
     0u,
     {speed_percent_motion, 0},
     0u,
     {speed_percent_definition, 0},
     1000,
     0u,
     1,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     4},
    {"24 bit length",
     {speed_percent_motion, 0},
     {speed_percent_unit, 0},
     16777217,
     0,
     0,
     0,
     0u,
     {speed_percent_motion, 0},
     0u,
     {speed_percent_definition, 0},
     33222212,
     0u,
     1,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     50},
    {"clamped",
     {speed_percent_motion, 0},
     {speed_percent_unit, 0},
     200,
     0,
     0,
     0,
     0u,
     {speed_percent_motion, 0},
     0u,
     {speed_percent_definition, 0},
     100,
     0u,
     1,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     100},
    {"road",
     {speed_percent_motion, 0},
     {speed_percent_unit, 0},
     106,
     0,
     0,
     0,
     0u,
     {speed_percent_named, 0},
     0u,
     {speed_percent_definition, 0},
     1000,
     0u,
     1,
     0,
     131072,
     0,
     0,
     0u,
     0u,
     0u,
     2048u,
     5},
    {"water",
     {speed_percent_motion, 0},
     {speed_percent_unit, 0},
     106,
     0,
     0,
     0,
     0u,
     {speed_percent_named, 0},
     0u,
     {speed_percent_definition, 0},
     1000,
     0u,
     1,
     131072,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     4096u,
     5},
    {"blocked",
     {speed_percent_motion, 0},
     {speed_percent_unit, 0},
     106,
     0,
     0,
     0,
     4u,
     {speed_percent_motion, 0},
     0u,
     {speed_percent_definition, 0},
     1000,
     0u,
     1,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0},
};
// End of reference cases pmphxnhxsw.

// Reference cases, generated: set ypyqqtnzsh, 8 cases. Do not edit by hand.
enum SignedSpeedBuffer : int8_t { signed_speed_motion, signed_speed_unit, signed_speed_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SignedSpeedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SignedSpeedCase {
    const char* name{};
    SignedSpeedRef motion_ref{};
    SignedSpeedRef unit_ref{};
    int32_t motion_along{};
    int32_t motion_cross{};
    int32_t motion_lateral{};
    uint16_t motion_flags{};
    SignedSpeedRef unit_motion{};
    uint32_t unit_carrier{};
    SignedSpeedRef unit_definition{};
    int32_t unit_speed_limit{};
    int32_t definition_max_velocity{};
    uint32_t definition_trait_flags{};
    int32_t result{};
};

inline constexpr SignedSpeedCase signed_speed_cases[] = {
    {"flyer negative",
     {signed_speed_motion, 0},
     {signed_speed_unit, 0},
     0,
     -163840,
     0,
     0u,
     {signed_speed_motion, 0},
     0u,
     {signed_speed_definition, 0},
     1048576,
     3145728,
     2048u,
     -31},
    {"ground review",
     {signed_speed_motion, 0},
     {signed_speed_unit, 0},
     0,
     163840,
     0,
     0u,
     {signed_speed_motion, 0},
     0u,
     {signed_speed_definition, 0},
     655360,
     1310720,
     0u,
     25},
    {"flyer small",
     {signed_speed_motion, 0},
     {signed_speed_unit, 0},
     0,
     12452,
     0,
     0u,
     {signed_speed_motion, 0},
     0u,
     {signed_speed_definition, 0},
     1000,
     1,
     2048u,
     10},
    {"flyer base",
     {signed_speed_motion, 0},
     {signed_speed_unit, 0},
     0,
     65536,
     0,
     0u,
     {signed_speed_motion, 0},
     0u,
     {signed_speed_definition, 0},
     65536,
     1,
     2048u,
     50},
    {"flyer above floor",
     {signed_speed_motion, 0},
     {signed_speed_unit, 0},
     0,
     131072,
     0,
     0u,
     {signed_speed_motion, 0},
     0u,
     {signed_speed_definition, 0},
     524288,
     1,
     2048u,
     50},
    {"flyer masked",
     {signed_speed_motion, 0},
     {signed_speed_unit, 0},
     0,
     72745,
     0,
     0u,
     {signed_speed_motion, 0},
     0u,
     {signed_speed_definition, 0},
     262146,
     1,
     2048u,
     56},
    {"ground one",
     {signed_speed_motion, 0},
     {signed_speed_unit, 0},
     0,
     600,
     0,
     0u,
     {signed_speed_motion, 0},
     0u,
     {signed_speed_definition, 0},
     100000,
     1,
     0u,
     1},
    {"ground negative",
     {signed_speed_motion, 0},
     {signed_speed_unit, 0},
     0,
     -106,
     0,
     0u,
     {signed_speed_motion, 0},
     0u,
     {signed_speed_definition, 0},
     1000,
     1,
     0u,
     -11},
};
// End of reference cases ypyqqtnzsh.

// Reference cases, generated: set zvsmtngsvq, 8 cases. Do not edit by hand.
enum TurnPercentBuffer : int8_t {
    turn_percent_motion,
    turn_percent_unit,
    turn_percent_definition,
    turn_percent_named
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TurnPercentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TurnPercentCase {
    const char* name{};
    TurnPercentRef motion_ref{};
    TurnPercentRef unit_ref{};
    int16_t motion_turn{};
    TurnPercentRef unit_motion{};
    uint32_t unit_carrier{};
    TurnPercentRef unit_definition{};
    int32_t definition_road_multiplier{};
    uint16_t definition_turn_rate{};
    uint16_t definition_turn_in_place{};
    uint16_t named_flags{};
    int32_t result{};
};

inline constexpr TurnPercentCase turn_percent_cases[] = {
    {"half",
     {turn_percent_motion, 0},
     {turn_percent_unit, 0},
     1,
     {turn_percent_motion, 0},
     0u,
     {turn_percent_definition, 0},
     0,
     2u,
     1u,
     0u,
     50},
    {"quarter",
     {turn_percent_motion, 0},
     {turn_percent_unit, 0},
     50,
     {turn_percent_motion, 0},
     0u,
     {turn_percent_definition, 0},
     0,
     200u,
     100u,
     0u,
     25},
    {"zero turn",
     {turn_percent_motion, 0},
     {turn_percent_unit, 0},
     0,
     {turn_percent_motion, 0},
     0u,
     {turn_percent_definition, 0},
     0,
     10u,
     10u,
     0u,
     0},
    {"full",
     {turn_percent_motion, 0},
     {turn_percent_unit, 0},
     10,
     {turn_percent_motion, 0},
     0u,
     {turn_percent_definition, 0},
     0,
     10u,
     10u,
     0u,
     100},
    {"road half",
     {turn_percent_motion, 0},
     {turn_percent_unit, 0},
     100,
     {turn_percent_named, 0},
     0u,
     {turn_percent_definition, 0},
     131072,
     100u,
     100u,
     2048u,
     50},
    {"wide road tie",
     {turn_percent_motion, 0},
     {turn_percent_unit, 0},
     1,
     {turn_percent_named, 0},
     0u,
     {turn_percent_definition, 0},
     1073758208,
     0u,
     4u,
     2048u,
     100},
    {"wide road sign",
     {turn_percent_motion, 0},
     {turn_percent_unit, 0},
     -32603,
     {turn_percent_named, 0},
     0u,
     {turn_percent_definition, 0},
     2147418112,
     1u,
     3u,
     2048u,
     -99},
    {"wide road high bit",
     {turn_percent_motion, 0},
     {turn_percent_unit, 0},
     10000,
     {turn_percent_named, 0},
     0u,
     {turn_percent_definition, 0},
     1073741824,
     4u,
     1u,
     2048u,
     61},
};
// End of reference cases zvsmtngsvq.

// Reference cases, generated: set yzrphnnyhq, 11 cases. Do not edit by hand.
enum MoveRateBuffer : int8_t { move_rate_motion, move_rate_unit, move_rate_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveRateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MoveRateCase {
    const char* name{};
    MoveRateRef motion_ref{};
    MoveRateRef unit_ref{};
    int32_t motion_along{};
    int32_t motion_lateral{};
    int32_t motion_speed{};
    int16_t motion_turn{};
    uint16_t motion_flags{};
    MoveRateRef unit_motion{};
    uint32_t unit_script{};
    uint32_t unit_carrier{};
    MoveRateRef unit_definition{};
    uint32_t unit_flags{};
    int32_t definition_move_rate_1{};
    int32_t definition_move_rate_2{};
    uint32_t definition_trait_flags{};
    /// Index into move_rate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_rate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MoveRateCase move_rate_cases[] = {
    {"band 1",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     0,
     0,
     10,
     0,
     0u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     0u,
     10,
     20,
     0u,
     0,
     1,
     0,
     1},
    {"band 2",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     0,
     0,
     20,
     0,
     0u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     4u,
     10,
     20,
     0u,
     1,
     1,
     1,
     1},
    {"band 3",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     0,
     0,
     21,
     0,
     0u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     8u,
     10,
     20,
     0u,
     2,
     1,
     2,
     1},
    {"blocked",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     0,
     0,
     21,
     0,
     4u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     12u,
     10,
     20,
     0u,
     3,
     1,
     3,
     1},
    {"turning",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     0,
     0,
     0,
     5,
     0u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     0u,
     10,
     20,
     0u,
     4,
     1,
     4,
     1},
    {"planar length",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     16777217,
     0,
     1,
     0,
     0u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     0u,
     16777216,
     33554432,
     2048u,
     5,
     1,
     5,
     1},
    {"carried while moving",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     0,
     0,
     30,
     0,
     0u,
     {move_rate_motion, 0},
     0u,
     1u,
     {move_rate_definition, 0},
     12u,
     10,
     20,
     0u,
     6,
     1,
     6,
     1},
    {"still carrying a band",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     0,
     0,
     0,
     0,
     0u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     8u,
     10,
     20,
     0u,
     7,
     1,
     7,
     1},
    {"turning by one on the spot",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     0,
     0,
     0,
     1,
     0u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     0u,
     10,
     20,
     0u,
     8,
     1,
     8,
     1},
    {"band three kept beside other flags",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     0,
     0,
     21,
     0,
     0u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     268435759u,
     10,
     20,
     0u,
     9,
     0,
     9,
     0},
    {"flyer measured on both axes",
     {move_rate_motion, 0},
     {move_rate_unit, 0},
     3000,
     -4000,
     1,
     0,
     0u,
     {move_rate_motion, 0},
     0u,
     0u,
     {move_rate_definition, 0},
     19u,
     4999,
     5000,
     2048u,
     9,
     1,
     9,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MoveRateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MoveRateChange move_rate_changes[] = {
    {move_rate_unit, 304, 0x04},
    {move_rate_unit, 304, 0x08},
    {move_rate_unit, 304, 0x0c},
    {move_rate_unit, 304, 0x00},
    {move_rate_unit, 304, 0x04},
    {move_rate_unit, 304, 0x08},
    {move_rate_unit, 304, 0x00},
    {move_rate_unit, 304, 0x00},
    {move_rate_unit, 304, 0x04},
    {move_rate_unit, 304, 0x1b},
};

enum MoveRateCalled : uint8_t { move_rate_calls_start };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MoveRateCall {
    MoveRateCalled called{};
    uint8_t argument_count{};
    MoveRateRef arguments[9]{};
    MoveRateRef result{};
};

inline constexpr MoveRateCall move_rate_calls[] = {
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {move_rate_calls_start,
     9,
     {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases yzrphnnyhq.

// Reference cases, generated: set pjhgpzsmkm, 3 cases. Do not edit by hand.
enum MotionModeBuffer : int8_t {
    motion_mode_motion,
    motion_mode_unit,
    motion_mode_definition,
    motion_mode_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MotionModeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MotionModeCase {
    const char* name{};
    MotionModeRef motion_ref{};
    MotionModeRef unit_ref{};
    int32_t mode{};
    int32_t motion_along{};
    int32_t motion_cross{};
    int32_t motion_lateral{};
    int32_t motion_speed{};
    uint16_t motion_flags{};
    MotionModeRef unit_definition{};
    MotionModeRef match_slot{};
    /// Index into motion_mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into motion_mode_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MotionModeCase motion_mode_cases[] = {
    {"same mode",
     {motion_mode_motion, 0},
     {motion_mode_unit, 0},
     3,
     0,
     0,
     0,
     0,
     3u,
     {motion_mode_definition, 0},
     {motion_mode_game, 0},
     0,
     0,
     0,
     0},
    {"mode five",
     {motion_mode_motion, 0},
     {motion_mode_unit, 0},
     5,
     0,
     0,
     0,
     0,
     1u,
     {motion_mode_definition, 0},
     {motion_mode_game, 0},
     0,
     0,
     0,
     1},
    {"reread after send",
     {motion_mode_motion, 0},
     {motion_mode_unit, 0},
     3,
     0,
     0,
     0,
     0,
     2050u,
     {motion_mode_definition, 0},
     {motion_mode_game, 0},
     0,
     2,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MotionModeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MotionModeChange motion_mode_changes[] = {
    {motion_mode_motion, 54, 0x07},
    {motion_mode_motion, 55, 0x10},
};

enum MotionModeCalled : uint8_t { motion_mode_calls_send };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MotionModeCall {
    MotionModeCalled called{};
    uint8_t argument_count{};
    MotionModeRef arguments[3]{};
    MotionModeRef result{};
};

inline constexpr MotionModeCall motion_mode_calls[] = {
    {motion_mode_calls_send, 3, {{motion_mode_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {motion_mode_calls_send, 3, {{motion_mode_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
};
// End of reference cases pjhgpzsmkm.

void check_mode() {
    reset_counts();
    Motion motion{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    KingdomsGame game{};
    ClassMotionHooks hooks{};
    hooks.send_activity = on_send;
    motion.flags = motion_mode_cases[0].motion_flags;
    oa::kingdoms::sim::movement::sim_set_motion_mode(
        motion, unit, game, links_of(&def, nullptr, nullptr), motion_mode_cases[0].mode, hooks
    );
    OA_CHECK(g_sends == static_cast<int>(motion_mode_cases[0].call_count));
    OA_CHECK(motion.flags == motion_mode_cases[0].motion_flags);

    reset_counts();
    motion.flags = motion_mode_cases[1].motion_flags;
    oa::kingdoms::sim::movement::sim_set_motion_mode(
        motion, unit, game, links_of(&def, nullptr, nullptr), motion_mode_cases[1].mode, hooks
    );
    OA_CHECK(g_sends == static_cast<int>(motion_mode_cases[1].call_count));
    OA_CHECK(
        g_sent_kind ==
        static_cast<int>(motion_mode_calls[motion_mode_cases[1].first_call].arguments[1].offset)
    );
    OA_CHECK(
        g_sent_active ==
        static_cast<int>(motion_mode_calls[motion_mode_cases[1].first_call].arguments[2].offset)
    );
    OA_CHECK(motion.flags == motion_mode_cases[1].motion_flags);

    reset_counts();
    motion.flags = motion_mode_cases[2].motion_flags;
    g_mode_motion = &motion;
    oa::kingdoms::sim::movement::sim_set_motion_mode(
        motion, unit, game, links_of(&def, nullptr, nullptr), motion_mode_cases[2].mode, hooks
    );
    g_mode_motion = nullptr;
    const uint16_t reread = static_cast<uint16_t>(
        motion_mode_changes[motion_mode_cases[2].first_change].value |
        (static_cast<uint16_t>(motion_mode_changes[motion_mode_cases[2].first_change + 1].value)
         << 8)
    );
    OA_CHECK(g_sends == static_cast<int>(motion_mode_cases[2].call_count));
    OA_CHECK(
        g_sent_kind ==
        static_cast<int>(motion_mode_calls[motion_mode_cases[2].first_call].arguments[1].offset)
    );
    OA_CHECK(
        g_sent_active ==
        static_cast<int>(motion_mode_calls[motion_mode_cases[2].first_call].arguments[2].offset)
    );
    OA_CHECK(motion.flags == reread);
}

void check_percents() {
    Motion motion{};
    Motion named{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    unit.motion = 1;
    unit.speed_limit = 0xa0000;
    def.max_velocity = 0x140000;
    motion.along = 0x30000;
    motion.lateral = 0x40000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_speed_percent(
            motion, unit, links_of(&def, nullptr, &motion)
        ) == speed_percent_cases[0].result
    );

    motion = {};
    unit.carrier = 1;
    unit.speed_limit = 0xa0000;
    motion.along = 0x30000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_speed_percent(
            motion, unit, links_of(&def, nullptr, &motion)
        ) == speed_percent_cases[1].result
    );

    unit.carrier = 0;
    motion = {};
    unit.speed_limit = 1000;
    def.max_velocity = 1;
    motion.along = 106;
    auto links = links_of(&def, nullptr, &named);
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) ==
        speed_percent_cases[2].result
    );
    motion.along = 35;
    unit.speed_limit = 1000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) ==
        speed_percent_cases[3].result
    );
    motion.along = 16777217;
    motion.lateral = 0;
    unit.speed_limit = 33222212;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) ==
        speed_percent_cases[4].result
    );
    motion.along = 200;
    unit.speed_limit = 100;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) ==
        speed_percent_cases[5].result
    );
    motion.along = 106;
    unit.speed_limit = 1000;
    named.flags = 0x800;
    def.road_multiplier = 0x20000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) ==
        speed_percent_cases[6].result
    );
    named.flags = 0x1000;
    def.road_multiplier = 0;
    def.water_multiplier = 0x20000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) ==
        speed_percent_cases[7].result
    );
    motion.flags = 4;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) ==
        speed_percent_cases[8].result
    );

    motion = {};
    named = {};
    def = {};
    unit.carrier = 0;
    unit.motion = 1;
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    unit.speed_limit = 0x100000;
    def.max_velocity = 0x300000;
    motion.cross = -0x28000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &motion)
        ) == signed_speed_cases[0].result
    );
    unit.speed_limit = 0xa0000;
    def.max_velocity = 0x140000;
    def.trait_flags = 0;
    motion.cross = 0x28000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &motion)
        ) == signed_speed_cases[1].result
    );
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    unit.speed_limit = 1000;
    def.max_velocity = 1;
    motion.cross = 12452;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == signed_speed_cases[2].result
    );
    unit.speed_limit = 0x10000;
    motion.cross = 0x10000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == signed_speed_cases[3].result
    );
    unit.speed_limit = 0x80000;
    def.max_velocity = 1;
    motion.cross = 0x20000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == signed_speed_cases[4].result
    );
    unit.speed_limit = 0x40002;
    motion.cross = 72745;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == signed_speed_cases[5].result
    );
    def.trait_flags = 0;
    unit.speed_limit = 100000;
    def.max_velocity = 1;
    motion.cross = 600;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == signed_speed_cases[6].result
    );
    unit.speed_limit = 1000;
    motion.cross = -106;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == signed_speed_cases[7].result
    );

    def.turn_rate = 2;
    def.turn_in_place_rate = 1;
    motion.turn = 1;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == turn_percent_cases[0].result
    );
    def.turn_rate = 200;
    def.turn_in_place_rate = 100;
    motion.turn = 50;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == turn_percent_cases[1].result
    );
    def.turn_rate = 10;
    def.turn_in_place_rate = 10;
    motion.turn = 0;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == turn_percent_cases[2].result
    );
    motion.turn = 10;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == turn_percent_cases[3].result
    );
    def.turn_rate = 100;
    def.turn_in_place_rate = 100;
    def.road_multiplier = 0x20000;
    named.flags = 0x800;
    motion.turn = 100;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == turn_percent_cases[4].result
    );
    def.turn_rate = 0;
    def.turn_in_place_rate = 4;
    def.road_multiplier = 0x40004000;
    motion.turn = 1;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == turn_percent_cases[5].result
    );
    def.turn_rate = 1;
    def.turn_in_place_rate = 3;
    def.road_multiplier = 0x7fff0000;
    motion.turn = -32603;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == turn_percent_cases[6].result
    );
    def.turn_rate = 4;
    def.turn_in_place_rate = 1;
    def.road_multiplier = 0x40000000;
    motion.turn = 10000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == turn_percent_cases[7].result
    );
}

// clang-format off
// Reference cases, generated: set yjzzxnyhhw, 9 cases. Do not edit by hand.
enum CarriedStepBuffer : int8_t { carried_step_motion, carried_step_carrier_motion, carried_step_unit, carried_step_carrier, carried_step_definition, carried_step_game, carried_step_place, carried_step_pose };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CarriedStepRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CarriedStepCase {
    const char* name{};
    CarriedStepRef motion_ref{};
    CarriedStepRef unit_ref{};
    int32_t motion_along{};
    int32_t motion_cross{};
    int32_t motion_lateral{};
    int32_t motion_speed{};
    uint16_t motion_flags{};
    int32_t carrier_motion_along{};
    int32_t carrier_motion_cross{};
    int32_t carrier_motion_lateral{};
    int32_t carrier_motion_speed{};
    uint16_t carrier_motion_flags{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    CarriedStepRef unit_carrier{};
    CarriedStepRef unit_definition{};
    /// Bit pattern.
    uint32_t unit_build_remaining{};
    int8_t unit_piece{};
    uint32_t unit_flags{};
    CarriedStepRef carrier_motion{};
    uint8_t definition_waterline{};
    uint32_t definition_trait_flags{};
    uint8_t game_sea_level{};
    int32_t place_point[3]{};
    uint32_t pose_bank_heading{};
    uint16_t pose_pitch{};
    CarriedStepRef match_slot{};
    /// Index into carried_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into carried_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CarriedStepCase carried_step_cases[] = {
    {"carrier that moves", {carried_step_motion, 0}, {carried_step_unit, 0}, 1, 2, 3, 4, 6146u, 70000, -5, -80000, 106301, 2u, 9u, 8u, 7u, {carried_step_carrier, 0}, {carried_step_definition, 0}, 0x00000000u, 2, 16793602u, {carried_step_carrier_motion, 0}, 0u, 0u, 0u, {4096, 5, 8192}, 572657937u, 13107u, {carried_step_game, 0}, 0, 22, 0, 3},
    {"carrier that cannot move", {carried_step_motion, 0}, {carried_step_unit, 0}, 1, 2, 3, 4, 6146u, 70000, -5, -80000, 106301, 2u, 9u, 8u, 7u, {carried_step_carrier, 0}, {carried_step_definition, 0}, 0x00000000u, 2, 16793602u, {-1, 0}, 0u, 0u, 0u, {4096, 5, 8192}, 572657937u, 13107u, {carried_step_game, 0}, 22, 12, 3, 3},
    {"floater above its waterline", {carried_step_motion, 0}, {carried_step_unit, 0}, 1, 2, 3, 4, 6146u, 70000, -5, -80000, 106301, 2u, 9u, 8u, 7u, {carried_step_carrier, 0}, {carried_step_definition, 0}, 0x00000000u, 2, 16793602u, {carried_step_carrier_motion, 0}, 5u, 524288u, 13u, {4096, 524289, 8192}, 572657937u, 13107u, {carried_step_game, 0}, 34, 22, 6, 3},
    {"floater lifted to its waterline", {carried_step_motion, 0}, {carried_step_unit, 0}, 1, 2, 3, 4, 6146u, 70000, -5, -80000, 106301, 2u, 9u, 8u, 7u, {carried_step_carrier, 0}, {carried_step_definition, 0}, 0x00000000u, 2, 16793602u, {carried_step_carrier_motion, 0}, 5u, 524288u, 13u, {4096, 458752, 8192}, 572657937u, 13107u, {carried_step_game, 0}, 56, 22, 9, 3},
    {"floater with a hull below the sea floor", {carried_step_motion, 0}, {carried_step_unit, 0}, 1, 2, 3, 4, 6146u, 70000, -5, -80000, 106301, 2u, 9u, 8u, 7u, {carried_step_carrier, 0}, {carried_step_definition, 0}, 0x00000000u, 2, 16793602u, {carried_step_carrier_motion, 0}, 5u, 524288u, 3u, {4096, -589824, 8192}, 572657937u, 13107u, {carried_step_game, 0}, 78, 22, 12, 3},
    {"ground unit under the sea", {carried_step_motion, 0}, {carried_step_unit, 0}, 1, 2, 3, 4, 6146u, 70000, -5, -80000, 106301, 2u, 9u, 8u, 7u, {carried_step_carrier, 0}, {carried_step_definition, 0}, 0x00000000u, 2, 16793602u, {carried_step_carrier_motion, 0}, 5u, 0u, 13u, {4096, 65536, 8192}, 572657937u, 13107u, {carried_step_game, 0}, 100, 22, 15, 3},
    {"carried under water", {carried_step_motion, 0}, {carried_step_unit, 0}, 1, 2, 3, 4, 6146u, 70000, -5, -80000, 106301, 2u, 9u, 8u, 7u, {carried_step_carrier, 0}, {carried_step_definition, 0}, 0x00000000u, 2, 16781314u, {carried_step_carrier_motion, 0}, 0u, 0u, 0u, {4096, 5, 8192}, 572657937u, 13107u, {carried_step_game, 0}, 122, 15, 18, 2},
    {"carried while dead", {carried_step_motion, 0}, {carried_step_unit, 0}, 1, 2, 3, 4, 6146u, 70000, -5, -80000, 106301, 2u, 9u, 8u, 7u, {carried_step_carrier, 0}, {carried_step_definition, 0}, 0x00000000u, 2, 16386u, {carried_step_carrier_motion, 0}, 0u, 0u, 0u, {4096, 5, 8192}, 572657937u, 13107u, {carried_step_game, 0}, 137, 16, 20, 2},
    {"carried while being built", {carried_step_motion, 0}, {carried_step_unit, 0}, 1, 2, 3, 4, 6146u, 70000, -5, -80000, 106301, 2u, 9u, 8u, 7u, {carried_step_carrier, 0}, {carried_step_definition, 0}, 0x3f000000u, 2, 16793602u, {carried_step_carrier_motion, 0}, 0u, 0u, 0u, {4096, 5, 8192}, 572657937u, 13107u, {carried_step_game, 0}, 153, 16, 22, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CarriedStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CarriedStepChange carried_step_changes[] = {
    {carried_step_motion, 8, 0x70},
    {carried_step_motion, 9, 0x11},
    {carried_step_motion, 10, 0x01},
    {carried_step_motion, 12, 0xfb},
    {carried_step_motion, 13, 0xff},
    {carried_step_motion, 14, 0xff},
    {carried_step_motion, 15, 0xff},
    {carried_step_motion, 16, 0x80},
    {carried_step_motion, 17, 0xc7},
    {carried_step_motion, 18, 0xfe},
    {carried_step_motion, 19, 0xff},
    {carried_step_motion, 32, 0x3d},
    {carried_step_motion, 33, 0x9f},
    {carried_step_motion, 34, 0x01},
    {carried_step_motion, 55, 0x00},
    {carried_step_unit, 124, 0x11},
    {carried_step_unit, 125, 0x11},
    {carried_step_unit, 126, 0x22},
    {carried_step_unit, 127, 0x22},
    {carried_step_unit, 128, 0x33},
    {carried_step_unit, 129, 0x33},
    {carried_step_unit, 305, 0x00},
    {carried_step_motion, 8, 0x00},
    {carried_step_motion, 12, 0x00},
    {carried_step_motion, 16, 0x00},
    {carried_step_motion, 32, 0x00},
    {carried_step_motion, 55, 0x00},
    {carried_step_unit, 124, 0x11},
    {carried_step_unit, 125, 0x11},
    {carried_step_unit, 126, 0x22},
    {carried_step_unit, 127, 0x22},
    {carried_step_unit, 128, 0x33},
    {carried_step_unit, 129, 0x33},
    {carried_step_unit, 305, 0x00},
    {carried_step_motion, 8, 0x70},
    {carried_step_motion, 9, 0x11},
    {carried_step_motion, 10, 0x01},
    {carried_step_motion, 12, 0xfb},
    {carried_step_motion, 13, 0xff},
    {carried_step_motion, 14, 0xff},
    {carried_step_motion, 15, 0xff},
    {carried_step_motion, 16, 0x80},
    {carried_step_motion, 17, 0xc7},
    {carried_step_motion, 18, 0xfe},
    {carried_step_motion, 19, 0xff},
    {carried_step_motion, 32, 0x3d},
    {carried_step_motion, 33, 0x9f},
    {carried_step_motion, 34, 0x01},
    {carried_step_motion, 55, 0x00},
    {carried_step_unit, 124, 0x11},
    {carried_step_unit, 125, 0x11},
    {carried_step_unit, 126, 0x22},
    {carried_step_unit, 127, 0x22},
    {carried_step_unit, 128, 0x33},
    {carried_step_unit, 129, 0x33},
    {carried_step_unit, 305, 0x00},
    {carried_step_motion, 8, 0x70},
    {carried_step_motion, 9, 0x11},
    {carried_step_motion, 10, 0x01},
    {carried_step_motion, 12, 0xfb},
    {carried_step_motion, 13, 0xff},
    {carried_step_motion, 14, 0xff},
    {carried_step_motion, 15, 0xff},
    {carried_step_motion, 16, 0x80},
    {carried_step_motion, 17, 0xc7},
    {carried_step_motion, 18, 0xfe},
    {carried_step_motion, 19, 0xff},
    {carried_step_motion, 32, 0x3d},
    {carried_step_motion, 33, 0x9f},
    {carried_step_motion, 34, 0x01},
    {carried_step_motion, 55, 0x00},
    {carried_step_unit, 124, 0x11},
    {carried_step_unit, 125, 0x11},
    {carried_step_unit, 126, 0x22},
    {carried_step_unit, 127, 0x22},
    {carried_step_unit, 128, 0x33},
    {carried_step_unit, 129, 0x33},
    {carried_step_unit, 305, 0x00},
    {carried_step_motion, 8, 0x70},
    {carried_step_motion, 9, 0x11},
    {carried_step_motion, 10, 0x01},
    {carried_step_motion, 12, 0xfb},
    {carried_step_motion, 13, 0xff},
    {carried_step_motion, 14, 0xff},
    {carried_step_motion, 15, 0xff},
    {carried_step_motion, 16, 0x80},
    {carried_step_motion, 17, 0xc7},
    {carried_step_motion, 18, 0xfe},
    {carried_step_motion, 19, 0xff},
    {carried_step_motion, 32, 0x3d},
    {carried_step_motion, 33, 0x9f},
    {carried_step_motion, 34, 0x01},
    {carried_step_motion, 55, 0x00},
    {carried_step_unit, 124, 0x11},
    {carried_step_unit, 125, 0x11},
    {carried_step_unit, 126, 0x22},
    {carried_step_unit, 127, 0x22},
    {carried_step_unit, 128, 0x33},
    {carried_step_unit, 129, 0x33},
    {carried_step_unit, 305, 0x00},
    {carried_step_motion, 8, 0x70},
    {carried_step_motion, 9, 0x11},
    {carried_step_motion, 10, 0x01},
    {carried_step_motion, 12, 0xfb},
    {carried_step_motion, 13, 0xff},
    {carried_step_motion, 14, 0xff},
    {carried_step_motion, 15, 0xff},
    {carried_step_motion, 16, 0x80},
    {carried_step_motion, 17, 0xc7},
    {carried_step_motion, 18, 0xfe},
    {carried_step_motion, 19, 0xff},
    {carried_step_motion, 32, 0x3d},
    {carried_step_motion, 33, 0x9f},
    {carried_step_motion, 34, 0x01},
    {carried_step_motion, 55, 0x00},
    {carried_step_unit, 124, 0x11},
    {carried_step_unit, 125, 0x11},
    {carried_step_unit, 126, 0x22},
    {carried_step_unit, 127, 0x22},
    {carried_step_unit, 128, 0x33},
    {carried_step_unit, 129, 0x33},
    {carried_step_unit, 305, 0x00},
    {carried_step_motion, 8, 0x70},
    {carried_step_motion, 9, 0x11},
    {carried_step_motion, 10, 0x01},
    {carried_step_motion, 12, 0xfb},
    {carried_step_motion, 13, 0xff},
    {carried_step_motion, 14, 0xff},
    {carried_step_motion, 15, 0xff},
    {carried_step_motion, 16, 0x80},
    {carried_step_motion, 17, 0xc7},
    {carried_step_motion, 18, 0xfe},
    {carried_step_motion, 19, 0xff},
    {carried_step_motion, 32, 0x3d},
    {carried_step_motion, 33, 0x9f},
    {carried_step_motion, 34, 0x01},
    {carried_step_motion, 55, 0x00},
    {carried_step_motion, 8, 0x70},
    {carried_step_motion, 9, 0x11},
    {carried_step_motion, 10, 0x01},
    {carried_step_motion, 12, 0xfb},
    {carried_step_motion, 13, 0xff},
    {carried_step_motion, 14, 0xff},
    {carried_step_motion, 15, 0xff},
    {carried_step_motion, 16, 0x80},
    {carried_step_motion, 17, 0xc7},
    {carried_step_motion, 18, 0xfe},
    {carried_step_motion, 19, 0xff},
    {carried_step_motion, 32, 0x3d},
    {carried_step_motion, 33, 0x9f},
    {carried_step_motion, 34, 0x01},
    {carried_step_motion, 55, 0x00},
    {carried_step_unit, 305, 0x00},
    {carried_step_motion, 8, 0x70},
    {carried_step_motion, 9, 0x11},
    {carried_step_motion, 10, 0x01},
    {carried_step_motion, 12, 0xfb},
    {carried_step_motion, 13, 0xff},
    {carried_step_motion, 14, 0xff},
    {carried_step_motion, 15, 0xff},
    {carried_step_motion, 16, 0x80},
    {carried_step_motion, 17, 0xc7},
    {carried_step_motion, 18, 0xfe},
    {carried_step_motion, 19, 0xff},
    {carried_step_motion, 32, 0x3d},
    {carried_step_motion, 33, 0x9f},
    {carried_step_motion, 34, 0x01},
    {carried_step_motion, 55, 0x00},
    {carried_step_unit, 305, 0x00},
};
enum CarriedStepCalled : uint8_t { carried_step_calls_piece_position, carried_step_calls_move_cell, carried_step_calls_piece_angles };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CarriedStepCall {
    CarriedStepCalled called{};
    uint8_t argument_count{};
    CarriedStepRef arguments[5]{};
    CarriedStepRef result{};
};
inline constexpr CarriedStepCall carried_step_calls[] = {
    {carried_step_calls_piece_position, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_place, 0}},
    {carried_step_calls_move_cell, 5, {{carried_step_unit, 0}, {-1, 4096}, {-1, 5}, {-1, 8192}, {-1, 2}}, {-1, 0}},
    {carried_step_calls_piece_angles, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_pose, 0}},
    {carried_step_calls_piece_position, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_place, 0}},
    {carried_step_calls_move_cell, 5, {{carried_step_unit, 0}, {-1, 4096}, {-1, 5}, {-1, 8192}, {-1, 2}}, {-1, 0}},
    {carried_step_calls_piece_angles, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_pose, 0}},
    {carried_step_calls_piece_position, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_place, 0}},
    {carried_step_calls_move_cell, 5, {{carried_step_unit, 0}, {-1, 4096}, {-1, 524289}, {-1, 8192}, {-1, 2}}, {-1, 0}},
    {carried_step_calls_piece_angles, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_pose, 0}},
    {carried_step_calls_piece_position, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_place, 0}},
    {carried_step_calls_move_cell, 5, {{carried_step_unit, 0}, {-1, 4096}, {-1, 524288}, {-1, 8192}, {-1, 2}}, {-1, 0}},
    {carried_step_calls_piece_angles, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_pose, 0}},
    {carried_step_calls_piece_position, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_place, 0}},
    {carried_step_calls_move_cell, 5, {{carried_step_unit, 0}, {-1, 4096}, {-1, 4294836224}, {-1, 8192}, {-1, 2}}, {-1, 0}},
    {carried_step_calls_piece_angles, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_pose, 0}},
    {carried_step_calls_piece_position, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_place, 0}},
    {carried_step_calls_move_cell, 5, {{carried_step_unit, 0}, {-1, 4096}, {-1, 65536}, {-1, 8192}, {-1, 2}}, {-1, 0}},
    {carried_step_calls_piece_angles, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_pose, 0}},
    {carried_step_calls_piece_position, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_place, 0}},
    {carried_step_calls_move_cell, 5, {{carried_step_unit, 0}, {-1, 4096}, {-1, 5}, {-1, 8192}, {-1, 2}}, {-1, 0}},
    {carried_step_calls_piece_position, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_place, 0}},
    {carried_step_calls_move_cell, 5, {{carried_step_unit, 0}, {-1, 4096}, {-1, 5}, {-1, 8192}, {-1, 2}}, {-1, 0}},
    {carried_step_calls_piece_position, 3, {{-2, 0}, {carried_step_carrier, 0}, {-1, 2}}, {carried_step_place, 0}},
    {carried_step_calls_move_cell, 5, {{carried_step_unit, 0}, {-1, 4096}, {-1, 5}, {-1, 8192}, {-1, 2}}, {-1, 0}},
};
// End of reference cases yjzzxnyhhw.
// clang-format on

/// Runs each recorded choice of a band and checks the flags and the script it left.
void check_move_rate() {
    for (const MoveRateCase& item : move_rate_cases) {
        reset_counts();
        Motion motion{};
        motion.along = item.motion_along;
        motion.lateral = item.motion_lateral;
        motion.speed = item.motion_speed;
        motion.turn = item.motion_turn;
        motion.flags = item.motion_flags;
        KingdomsUnit unit{};
        unit.motion = 1;
        unit.script = item.unit_script;
        unit.carrier = item.unit_carrier;
        unit.flags = item.unit_flags;
        KingdomsUnitDef def{};
        def.move_rate_1 = item.definition_move_rate_1;
        def.move_rate_2 = item.definition_move_rate_2;
        def.trait_flags = item.definition_trait_flags;
        ScriptCallHooks scripts{};
        scripts.start_named_script = on_start;
        oa::kingdoms::sim::movement::sim_set_move_rate(
            motion, unit, links_of(&def, nullptr, &motion), scripts
        );
        auto flags = std::bit_cast<std::array<uint8_t, sizeof unit.flags>>(item.unit_flags);
        for (uint32_t change = 0; change < item.change_count; ++change) {
            const MoveRateChange& byte = move_rate_changes[item.first_change + change];
            const uint32_t place = byte.offset - offsetof(KingdomsUnit, flags);
            OA_CHECK(byte.buffer == move_rate_unit && place < sizeof flags);
            flags.at(place) = byte.value;
        }
        OA_CHECK(unit.flags == std::bit_cast<uint32_t>(flags));
        OA_CHECK(g_move_calls == static_cast<int>(item.call_count));
        for (uint32_t call = 0; call < item.call_count; ++call) {
            // The object and the name come before the seven numbers.
            const auto& arguments = move_rate_calls[item.first_call + call].arguments;
            for (std::size_t index = 0; index < g_rate_args.size(); ++index)
                OA_CHECK(g_rate_args[index] == arguments[index + 2].offset);
        }
    }
}

/// Runs each recorded step of a carried unit.
///
/// The recording answers the move of the unit's cell, so the place it was given is compared with
/// the place the unit has here.
void check_recorded_carries() {
    auto game = std::make_unique<KingdomsGame>();
    for (const CarriedStepCase& item : carried_step_cases) {
        reset_counts();
        game->sea_level = item.game_sea_level;
        Motion motion{};
        motion.along = item.motion_along;
        motion.cross = item.motion_cross;
        motion.lateral = item.motion_lateral;
        motion.speed = item.motion_speed;
        motion.flags = item.motion_flags;
        Motion carrier_motion{};
        carrier_motion.along = item.carrier_motion_along;
        carrier_motion.cross = item.carrier_motion_cross;
        carrier_motion.lateral = item.carrier_motion_lateral;
        carrier_motion.speed = item.carrier_motion_speed;
        carrier_motion.flags = item.carrier_motion_flags;
        KingdomsUnit carrier{};
        const bool moves = item.carrier_motion.buffer == carried_step_carrier_motion;
        carrier.motion = moves ? 1 : 0;
        KingdomsUnit unit{};
        unit.carrier = 1;
        unit.attach_piece = item.unit_piece;
        unit.bank = item.unit_bank;
        unit.heading = item.unit_heading;
        unit.pitch = item.unit_pitch;
        unit.flags = item.unit_flags;
        unit.build_remaining = bits_to_float(item.unit_build_remaining);
        KingdomsUnitDef def{};
        def.waterline = item.definition_waterline;
        def.trait_flags = item.definition_trait_flags;
        std::copy(std::begin(item.place_point), std::end(item.place_point), std::begin(g_piece));
        g_pose.bank_heading = item.pose_bank_heading;
        g_pose.pitch = item.pose_pitch;
        ClassMotionHooks hooks{};
        map::FootprintHooks footprint{};
        bind_carry(hooks, footprint);
        KingdomsPlayer seat{};
        UnitLinks links = links_of(&def, &seat, &motion);
        links.carrier = &carrier;
        links.carrier_motion = moves ? &carrier_motion : nullptr;
        map::MapWorld world{};
        world.game = game.get();

        std::array<uint8_t, sizeof(Motion)> motion_expected{};
        std::memcpy(motion_expected.data(), &motion, sizeof motion);
        std::array<uint8_t, sizeof(KingdomsUnit)> unit_expected{};
        std::memcpy(unit_expected.data(), &unit, sizeof unit);
        for (uint32_t change = 0; change < item.change_count; ++change) {
            const CarriedStepChange& byte = carried_step_changes[item.first_change + change];
            if (byte.buffer == carried_step_motion)
                motion_expected.at(byte.offset) = byte.value;
            else
                unit_expected.at(byte.offset) = byte.value;
            OA_CHECK(byte.buffer == carried_step_motion || byte.buffer == carried_step_unit);
        }
        KingdomsUnit wanted{};
        std::memcpy(&wanted, unit_expected.data(), sizeof wanted);

        oa::kingdoms::sim::movement::sim_step_carried_or_ground(
            motion, unit, *game, links, hooks, world, footprint
        );
        OA_CHECK(std::memcmp(&motion, motion_expected.data(), sizeof motion) == 0);
        OA_CHECK(unit.bank == wanted.bank && unit.heading == wanted.heading);
        OA_CHECK(unit.pitch == wanted.pitch && unit.flags == wanted.flags);
        OA_CHECK(g_pieces + g_poses + 1 == static_cast<int>(item.call_count));
        const CarriedStepCall& placed = carried_step_calls[item.first_call + 1];
        OA_CHECK(placed.called == carried_step_calls_move_cell);
        OA_CHECK(unit.pos_x == static_cast<int32_t>(placed.arguments[1].offset));
        OA_CHECK(unit.pos_y == static_cast<int32_t>(placed.arguments[2].offset));
        OA_CHECK(unit.pos_z == static_cast<int32_t>(placed.arguments[3].offset));
    }
}

void check_init_motion() {
    reset_counts();
    Motion motion{};
    motion.flags = 0xffff;
    motion.moved_tick = 0x11111111u;
    motion.rest_heading = static_cast<int16_t>(0x5a5a);
    motion.started_degrees = 77;
    motion.due = 44;
    motion.stamp = 55;
    KingdomsUnit pool[2]{};
    KingdomsUnit& unit = pool[1];
    const UnitWindow window{pool, &pool[1]};
    KingdomsUnitDef def{};
    def.movement_class = 9;
    KingdomsPlayer seat{};
    Navigator path{};
    path.point_count = 7;
    path.stamp = 9;
    path.flags = 0x17;
    NavigatorOffer offer{};
    offer.path = &path;
    NavigatorHooks built{};
    auto& returned = oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window, built
    );
    OA_CHECK(&returned == &motion);
    OA_CHECK(motion.flags == 0xe001);
    OA_CHECK(motion.moved_tick == 0x11111111u);
    OA_CHECK(motion.rest_heading == static_cast<int16_t>(0x5a5a));
    OA_CHECK(motion.started_degrees == 0);
    OA_CHECK(motion.due == 0 && motion.stamp == 0);
    OA_CHECK(motion.movement_class == 9);
    OA_CHECK(motion.navigator == 1);
    OA_CHECK(path.kind == 3u && path.goal == 0 && path.unit == 1);
    OA_CHECK(path.point_count == 0 && path.stamp == 0);
    OA_CHECK(path.flags == 0x08);
    OA_CHECK(motion.along == 0 && motion.damped_x == 0);

    LocalFlyer local{};
    local.flag = 0xff;
    offer = {};
    offer.local_flyer = &local;
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    seat.occupied = 0;
    seat.status = 0;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window, built
    );
    OA_CHECK(motion.navigator == 1);
    OA_CHECK(local.prefix.kind == navigator_kind_local_vtol);
    OA_CHECK(local.flag == 0xf9);

    RemoteFlyer remote_flyer{};
    remote_flyer.carried = 0xff;
    remote_flyer.prefix.kind = 9;
    local.prefix.kind = 4;
    offer = {};
    offer.local_flyer = &local;
    offer.remote_flyer = &remote_flyer;
    seat.occupied = 1;
    seat.status = 3;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window, built
    );
    OA_CHECK(motion.navigator == 1);
    OA_CHECK(remote_flyer.prefix.kind == navigator_kind_remote_vtol);
    OA_CHECK(remote_flyer.carried == 0xff);
    OA_CHECK(local.prefix.kind == 4);

    offer = {};
    offer.local_flyer = &local;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window, built
    );
    OA_CHECK(motion.navigator == 0);

    def.trait_flags = 0;
    seat.occupied = 1;
    seat.status = 3;
    RemotePath remote{};
    remote.count = 9;
    remote.spare = 8;
    remote.copied = 7;
    offer = {};
    offer.remote = &remote;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window, built
    );
    OA_CHECK(motion.navigator == 1);
    OA_CHECK(remote.count == 0 && remote.spare == 0 && remote.copied == 0);
    OA_CHECK(remote.kind == 4u && remote.goal == 0 && remote.unit == 1);

    seat.occupied = 0;
    seat.status = 3;
    path.flags = 0x17;
    path.point_count = 7;
    remote.count = 9;
    offer = {};
    offer.path = &path;
    offer.remote = &remote;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window, built
    );
    OA_CHECK(motion.navigator == 1);
    OA_CHECK(path.flags == 0x08);
    OA_CHECK(remote.count == 9);

    seat.occupied = 1;
    seat.status = 2;
    path.flags = 0x17;
    remote.count = 9;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window, built
    );
    OA_CHECK(path.flags == 0x08);
    OA_CHECK(remote.count == 9);

    offer = {};
    remote.count = 9;
    seat.status = 3;
    seat.occupied = 1;
    def.trait_flags = 0;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window, built
    );
    OA_CHECK(motion.navigator == 0);
    OA_CHECK(remote.count == 9);

    Motion cleared{};
    cleared.flags = 0;
    Navigator kept{};
    offer = {};
    offer.path = &kept;
    seat.occupied = 0;
    seat.status = 0;
    def.trait_flags = 0;
    oa::kingdoms::sim::movement::sim_init_motion(
        cleared, unit, links_of(&def, &seat, nullptr), offer, window, built
    );
    OA_CHECK(cleared.flags == 1);
}

void check_step_and_flyer() {
    reset_counts();
    auto game = std::make_unique<KingdomsGame>();
    Motion motion{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    KingdomsPlayer seat{};
    unit.motion = 1;
    unit.flags = 1;
    unit.footprint_x = 0;
    unit.footprint_z = 0;
    unit.pos_y = 9 << 16;
    game->sea_level = 10;
    motion.flags = 0x2001;
    motion.navigator = 1;
    ClassMotionHooks hooks{};
    GroundHooks ground{};
    ScriptCallHooks scripts{};
    bind_ground(hooks, ground, scripts);
    LiveNavigator live{};
    int object = 1;
    live.object = &object;
    map::PlotAtHooks plots{};
    map::MapWorld world{};
    map::FootprintHooks footprint{};
    oa::kingdoms::sim::movement::sim_step_motion(
        motion,
        unit,
        *game,
        links_of(&def, &seat, &motion),
        live,
        hooks,
        ground,
        scripts,
        plots,
        world,
        footprint
    );
    OA_CHECK(motion.flags == 0x3801);
    OA_CHECK(g_phases.empty());
    OA_CHECK(g_steps == 1 && g_queries == 1 && g_steers == 1 && g_sfx == 1);

    game->phase_timer.phase_marks = 1;
    game->sim_tick = 5;
    motion.due = 5;
    hooks.navigator_query = on_query_due;
    reset_counts();
    oa::kingdoms::sim::movement::sim_step_motion(
        motion,
        unit,
        *game,
        links_of(&def, &seat, &motion),
        live,
        hooks,
        ground,
        scripts,
        plots,
        world,
        footprint
    );
    OA_CHECK(g_orders == 1);
    OA_CHECK(g_phases.size() == 6);
    OA_CHECK(g_phases[0] == 0x26 && g_phases[1] == 0x29 && g_phases[2] == 0x29);
    OA_CHECK(g_phases[3] == 0x19 && g_phases[4] == 0x29 && g_phases[5] == 0x28);

    // An aircraft that just landed comes to rest before the flight phase ends.
    reset_counts();
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    motion.along = 134567;
    motion.cross = -21123;
    motion.lateral = -45213;
    motion.speed = 420117;
    motion.turn = 23;
    oa::kingdoms::sim::movement::sim_step_motion(
        motion,
        unit,
        *game,
        links_of(&def, &seat, &motion),
        live,
        hooks,
        ground,
        scripts,
        plots,
        world,
        footprint
    );
    OA_CHECK(motion.along == 0 && motion.cross == 0 && motion.lateral == 0);
    OA_CHECK(motion.speed == 0 && motion.turn == 0);
    OA_CHECK(g_phases.size() == 6 && g_phases.back() == 0x27);
    def.trait_flags = 0;

    reset_counts();
    Motion level{};
    KingdomsUnit dry{};
    dry.motion = 1;
    dry.flags = 1;
    dry.pos_y = 10 << 16;
    level.flags = 0x2001;
    level.navigator = 1;
    game->sea_level = 10;
    game->phase_timer.phase_marks = 0;
    oa::kingdoms::sim::movement::sim_step_motion(
        level,
        dry,
        *game,
        links_of(&def, &seat, &level),
        live,
        hooks,
        ground,
        scripts,
        plots,
        world,
        footprint
    );
    OA_CHECK(level.flags == 0x2801);

    Motion deep{};
    KingdomsUnit under{};
    under.motion = 1;
    under.flags = 1;
    under.pos_y = 100 << 16;
    deep.flags = 0x2001;
    deep.navigator = 1;
    game->sea_level = 200;
    oa::kingdoms::sim::movement::sim_step_motion(
        deep,
        under,
        *game,
        links_of(&def, &seat, &deep),
        live,
        hooks,
        ground,
        scripts,
        plots,
        world,
        footprint
    );
    OA_CHECK(deep.flags == 0x3801);

    reset_counts();
    Motion rated{};
    KingdomsUnit walker{};
    walker.motion = 1;
    walker.flags = 1u | (2u << 2);
    walker.pos_y = 0;
    rated.flags = 1;
    rated.navigator = 1;
    rated.speed = 10;
    game->sea_level = 0;
    KingdomsUnitDef rates{};
    rates.move_rate_1 = 1000000;
    rates.move_rate_2 = 2000000;
    oa::kingdoms::sim::movement::sim_step_motion(
        rated,
        walker,
        *game,
        links_of(&rates, &seat, &rated),
        live,
        hooks,
        ground,
        scripts,
        plots,
        world,
        footprint
    );
    OA_CHECK(g_move_calls == 1);
    OA_CHECK(g_rate_args[0] == 0 && g_rate_args[1] == 1 && g_rate_args[2] == 1);
    OA_CHECK(g_rate_args[3] == 0 || g_rate_args[3] == 1);
    OA_CHECK(g_rate_args[4] == 0 && g_rate_args[5] == 0 && g_rate_args[6] == 0);
}

void check_carried_and_ground() {
    reset_counts();
    auto game = std::make_unique<KingdomsGame>();
    Motion motion{};
    KingdomsUnit unit{};
    KingdomsUnit carrier{};
    KingdomsUnitDef def{};
    KingdomsPlayer seat{};
    unit.carrier = 1;
    unit.flags = OA_KINGDOMS_UNIT_ALIVE | 0x4000;
    unit.attach_piece = 2;
    motion.flags = 0xfffc;
    g_piece[0] = 0x1000;
    g_piece[1] = 5;
    g_piece[2] = 0x2000;
    ClassMotionHooks hooks{};
    map::FootprintHooks footprint{};
    bind_carry(hooks, footprint);
    g_pose.bank_heading = 0x00030002u;
    g_pose.pitch = 4;
    unit.build_remaining = 0;
    UnitLinks links = links_of(&def, &seat, &motion);
    links.carrier = &carrier;
    map::MapWorld world{};
    world.game = game.get();
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.pos_x == 0x1000 && unit.pos_y == 5 && unit.pos_z == 0x2000);
    OA_CHECK(unit.flags == OA_KINGDOMS_UNIT_ALIVE);
    OA_CHECK(motion.flags == 0xe7fc);
    OA_CHECK(g_poses == 1 && g_stamps == 0 && g_retargets == 0);
    OA_CHECK(unit.bank == 2 && unit.heading == 3 && unit.pitch == 4);

    reset_counts();
    def.trait_flags = OA_KINGDOMS_TRAIT_FLOATER;
    def.waterline = 5;
    game->sea_level = 3;
    g_piece[1] = -200000;
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.pos_y == -131072);

    reset_counts();
    unit.flags = OA_KINGDOMS_UNIT_ALIVE | 0x1000;
    unit.bank = 9;
    unit.build_remaining = 0;
    g_piece[1] = 5;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(g_poses == 0);
    OA_CHECK(unit.bank == 9);

    reset_counts();
    unit = {};
    motion = {};
    def = {};
    carrier = {};
    unit.carrier = 1;
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.bank = 1;
    unit.heading = 2;
    unit.pitch = 3;
    unit.build_remaining = bits_to_float(0x7fc00000u);
    g_piece[0] = 0x100000;
    g_piece[1] = 0;
    g_piece[2] = 0x100000;
    g_pose.bank_heading = 0x22221111u;
    g_pose.pitch = 0x3333;
    links = links_of(&def, &seat, &motion);
    links.carrier = &carrier;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(g_pieces == 1 && g_stamps == 1 && g_retargets == 1 && g_poses == 1);
    OA_CHECK(unit.bank == 0x1111 && unit.heading == 0x2222 && unit.pitch == 0x3333);
    OA_CHECK(unit.pos_x == 0x100000 && unit.pos_z == 0x100000);

    reset_counts();
    unit = {};
    motion = {};
    def = {};
    carrier = {};
    unit.carrier = 1;
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.bank = 1;
    unit.heading = 2;
    unit.pitch = 3;
    unit.build_remaining = 0.5f;
    g_piece[0] = 0x1000;
    g_piece[1] = 5;
    g_piece[2] = 0x2000;
    g_pose.bank_heading = 0x22221111u;
    g_pose.pitch = 0x3333;
    links = links_of(&def, &seat, &motion);
    links.carrier = &carrier;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(g_poses == 0);
    OA_CHECK(unit.bank == 1 && unit.heading == 2 && unit.pitch == 3);

    reset_counts();
    unit = {};
    motion = {};
    def = {};
    unit.pos_x = 0;
    motion.along = 0x7ffff;
    links = links_of(&def, &seat, &motion);
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.cell[0] == 0 && unit.pos_x == 0x7ffff);
    OA_CHECK(unit.flags == 0x4000);

    reset_counts();
    unit.flags = 0;
    motion.along = 0;
    motion.flags = 0;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.flags == 0);
}

void check_classes() {
    oa::kingdoms::sim::movement::PathShoreSample sample{};
    std::fill_n(
        reinterpret_cast<unsigned char*>(&sample), sizeof sample, static_cast<unsigned char>(0x11)
    );
    oa::kingdoms::sim::movement::sim_clear_sample_24(sample);
    OA_CHECK(sample.live == 0);
    OA_CHECK(sample.shores[0].column == 0xffff && sample.shores[0].row == 0xffff);
    OA_CHECK(sample.shores[23].column == 0xffff && sample.shores[23].row == 0xffff);
    OA_CHECK(sample.tile.column == 0xffff && sample.tile.row == 0xffff);

    MovementClass cleared{};
    std::memset(cleared.carried, 0x5a, sizeof cleared.carried);
    oa::kingdoms::sim::movement::sim_clear_movement_class(cleared);
    OA_CHECK(cleared.carried[0] == 0);
    OA_CHECK(cleared.carried[4] == 0 && cleared.carried[5] == 0x5a);
    OA_CHECK(cleared.carried[0x10] == 0 && cleared.carried[0x13] == 0);
    OA_CHECK(cleared.carried[0x14] == 0 && cleared.carried[0x15] == 0x5a);
    OA_CHECK(cleared.carried[0x28] == 0);
    OA_CHECK(cleared.carried[0x1a8] == 0);
    OA_CHECK(cleared.carried[0x318] == 0 && cleared.carried[0x319] == 0x5a);

    MovementClass opened{};
    std::fill_n(
        reinterpret_cast<unsigned char*>(&opened), sizeof opened, static_cast<unsigned char>(0x5a)
    );
    oa::kingdoms::sim::movement::sim_init_movement_class(opened);
    OA_CHECK(opened.max_water_depth == 10000 && opened.bad_max_water_depth == 10000);
    OA_CHECK(opened.min_water_depth == -10000 && opened.bad_min_water_depth == -10000);
    OA_CHECK(opened.max_slope == 255 && opened.name == 0);
    OA_CHECK(opened.near_tick == 0 && opened.far_tick == 0 && opened.noted_unit == 0);
    OA_CHECK(load_kept(opened, 2) == 0);

    MovementClass held{};
    held.name = 9;
    std::memset(held.carried, 0x5a, sizeof held.carried);
    std::memcpy(held.kept + 8, "\x04\x00\x00\x00", 4);
    oa::kingdoms::sim::movement::sim_free_movement_class(held);
    OA_CHECK(held.name == 9);
    OA_CHECK(load_kept(held, 2) == 4);
    OA_CHECK(held.carried[4] == 0x5a);
    OA_CHECK(load_carried(held, 0x8) == 0);
    OA_CHECK(held.carried[0x17] == 0x5a);
    OA_CHECK(load_carried(held, 0x18) == 0);
    OA_CHECK(held.carried[0x23] == 0);
    OA_CHECK(load_carried(held, 0x19c) == 0);
    OA_CHECK(load_carried(held, 0x1ac) == 0);

    auto table = std::make_unique<MovementTable>();
    table->classes[0].name = 1;
    std::memcpy(table->names[0], "First", sizeof "First");
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_find_movement_class(*table, "first") == &table->classes[0]
    );
    OA_CHECK(oa::kingdoms::sim::movement::sim_find_movement_class(*table, "") == nullptr);
    table->classes[31].name = 32;
    std::memcpy(table->names[31], "Last", sizeof "Last");
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_find_movement_class(*table, "last") == &table->classes[31]
    );
    OA_CHECK(oa::kingdoms::sim::movement::sim_find_movement_class(*table, "Z") == nullptr);
    std::memcpy(table->names[31], "Zed", sizeof "Zed");
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_find_movement_class(*table, "zed") == &table->classes[31]
    );
    OA_CHECK(oa::kingdoms::sim::movement::sim_find_movement_class(*table, "Ze") == nullptr);
    table->classes[0].name = 0;
    std::memcpy(table->names[0], "zed", sizeof "zed");
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_find_movement_class(*table, "zed") == &table->classes[31]
    );
    OA_CHECK(oa::kingdoms::sim::movement::sim_find_movement_class(*table, "nope") == nullptr);

    std::vector<uint32_t> words(3, 0x11111111u);
    ClassGrid grid{words};
    MovementClass sized{};
    sized.far_tick = 9;
    sized.near_tick = 8;
    sized.noted_unit = 7;
    oa::kingdoms::sim::movement::sim_alloc_class_grid(sized, 3, 8, grid);
    OA_CHECK(load_kept(sized, 0) == 3 && load_kept(sized, 1) == 8 && load_kept(sized, 2) == 1);
    OA_CHECK(words[0] == 0x11111111u);
    OA_CHECK(sized.far_tick == 0 && sized.near_tick == 0 && sized.noted_unit == 0);

    MovementClass one{};
    std::vector<uint32_t> one_word(1, 0);
    ClassGrid one_grid{one_word};
    oa::kingdoms::sim::movement::sim_alloc_class_grid(one, 1, 1, one_grid);
    OA_CHECK(load_kept(one, 2) == 1);

    MovementClass empty{};
    store_kept(empty, 2, 4);
    ClassGrid no_cells{};
    oa::kingdoms::sim::movement::sim_alloc_class_grid(empty, 0, 0, no_cells);
    OA_CHECK(load_kept(empty, 2) == 0);

    std::vector<uint32_t> full(4, 0x77777777u);
    ClassGrid path{full};
    MovementClass rect{};
    store_kept(rect, 0, 4);
    store_kept(rect, 1, 8);
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(2, 2), pack(1, 1), 0);
    OA_CHECK(full[2] == 0x77774477u);
    std::fill(full.begin(), full.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(1, 1), pack(2, 2), 0);
    OA_CHECK(full[0] == 0x77777777u);
    OA_CHECK(full[1] == 0x77774447u);
    OA_CHECK(full[2] == 0x77774247u);
    OA_CHECK(cell_nibble(full, 4, 3, 2) == 4);
    std::fill(full.begin(), full.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(1, 1), pack(2, 2), 1);
    OA_CHECK(full[2] == 0x77774047u);
    std::fill(full.begin(), full.end(), 0x33333333u);
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(1, 1), pack(2, 2), 0);
    OA_CHECK(cell_nibble(full, 4, 2, 2) == 2);
    std::fill(full.begin(), full.end(), 0x55555555u);
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(1, 1), pack(2, 2), 0);
    OA_CHECK(cell_nibble(full, 4, 2, 3) == 4);
    std::fill(full.begin(), full.end(), 0x77777777u);
    rect.footprint_z = 1;
    rect.footprint_x = 0;
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(2, 2), pack(1, 1), 0);
    OA_CHECK(cell_nibble(full, 4, 2, 1) == 4);
    std::fill(full.begin(), full.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(0, 0), pack(-1, -1), 0);
    OA_CHECK(full[0] == 0x77777777u);

    std::fill(full.begin(), full.end(), 0x77777777u);
    for (int column = 1; column <= 3; ++column) {
        full[static_cast<std::size_t>(column)] &= ~(0xfu << 20);
    }
    rect.footprint_x = 0;
    rect.footprint_z = 0;
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(1, 1), pack(2, 2), 0);
    OA_CHECK(cell_nibble(full, 4, 1, 3) == 4);
    OA_CHECK(cell_nibble(full, 4, 1, 5) == 0);

    std::vector<uint32_t> narrow(1, 0x77777777u);
    ClassGrid narrow_grid{narrow};
    MovementClass thin{};
    store_kept(thin, 0, 1);
    store_kept(thin, 1, 8);
    oa::kingdoms::sim::movement::sim_lower_class_rect(thin, narrow_grid, pack(0, 1), pack(0, 0), 0);
    OA_CHECK(cell_nibble(narrow, 1, 0, 1) == 4);
    OA_CHECK(cell_nibble(narrow, 1, 0, 0) == 7);

    table->classes[0].name = 3;
    store_kept(table->classes[0], 0, 9);
    store_kept(table->classes[0], 1, 9);
    store_kept(table->classes[0], 2, 6);
    store_kept(table->classes[31], 0, 9);
    store_kept(table->classes[31], 1, 9);
    store_kept(table->classes[31], 2, 6);
    oa::kingdoms::sim::movement::sim_free_movement_classes(*table);
    OA_CHECK(table->classes[0].name == 0);
    OA_CHECK(table->classes[31].name == 0);
    OA_CHECK(load_kept(table->classes[0], 0) == 0 && load_kept(table->classes[0], 1) == 0);
    OA_CHECK(load_kept(table->classes[0], 2) == 0);
    OA_CHECK(load_kept(table->classes[31], 0) == 0 && load_kept(table->classes[31], 1) == 0);
    OA_CHECK(load_kept(table->classes[31], 2) == 0);
}

void arm_window_class(MovementClass& move_class) {
    move_class.name = 1;
    store_kept(move_class, 0, 4);
    store_kept(move_class, 1, 8);
}

void check_windows() {
    reset_counts();
    auto game = std::make_unique<KingdomsGame>();
    MovementClass move_class{};
    arm_window_class(move_class);
    std::vector<uint32_t> words(4, 0x77777777u);
    ClassGrid grid{words};
    KingdomsUnit slots[5]{};
    KingdomsUnit& cursor = slots[4];
    cursor.motion = 1;
    cursor.flags = OA_KINGDOMS_UNIT_ALIVE | 1;
    const UnitWindow window{slots, &slots[4]};
    Motion motion{};
    motion.stamp = 0;
    std::vector<KingdomsUnit> units(2);
    units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[0].motion = 1;
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[1].motion = 1;
    std::vector<Motion> stored(2);
    std::vector<Motion*> view{&stored[0], &stored[1]};
    ClassPassability samples{};
    game->map_tiles_x = 4;
    game->map_tiles_y = 8;
    std::array<map::MapPlot, 32> plots{};
    samples.world.game = game.get();
    samples.world.plots = plots.data();
    cursor.cell[0] = 3;
    game->sim_tick = 10;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 1, window, samples
    );
    OA_CHECK(move_class.near_tick == 0);
    OA_CHECK(move_class.noted_unit == 4u);
    game->sim_tick = 11;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 1, window, samples
    );
    OA_CHECK(move_class.near_tick == 1);
    game->sim_tick = 150;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 1, window, samples
    );
    OA_CHECK(move_class.far_tick == 0);
    game->sim_tick = 151;
    reset_counts();
    std::fill(words.begin(), words.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 1, window, samples
    );
    OA_CHECK(move_class.far_tick == 1);
    OA_CHECK(words[0] != 0x77777777u && words[3] != 0x77777777u);
    std::fill(words.begin(), words.end(), 0x77777777u);

    reset_counts();
    move_class.near_tick = 5;
    motion.stamp = 5;
    game->sim_tick = 0;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 0, window, samples
    );
    OA_CHECK(words[0] == 0x77777777u && words[3] == 0x77777777u);

    reset_counts();
    std::fill(words.begin(), words.end(), 0x77777777u);
    move_class.near_tick = 0;
    move_class.far_tick = 0;
    game->sim_tick = 20;
    stored[1].stamp = 10;
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE | 1;
    units[1].cell[0] = 0;
    units[1].cell[1] = 0;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 0, window, samples
    );
    OA_CHECK(words[0] == 0x77777777u);

    reset_counts();
    std::fill(words.begin(), words.end(), 0x77777777u);
    move_class.near_tick = 0;
    move_class.far_tick = 0;
    stored[1].stamp = 0;
    game->sim_tick = 20;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 0, window, samples
    );
    OA_CHECK(words[0] != 0x77777777u);

    std::fill(words.begin(), words.end(), 0x77777777u);
    std::vector<KingdomsUnit> only(1);
    only[0].flags = OA_KINGDOMS_UNIT_ALIVE | 1;
    only[0].motion = 1;
    Motion only_motion{};
    only_motion.stamp = 0;
    std::vector<Motion*> only_view{&only_motion};
    motion.stamp = 50;
    move_class.near_tick = 0;
    move_class.far_tick = 0;
    game->sim_tick = 20;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, only, only_view, *game, 0, window, samples
    );
    OA_CHECK(words[0] == 0x77777777u);

    std::fill(words.begin(), words.end(), 0x77777777u);
    move_class.near_tick = 200;
    move_class.far_tick = 5;
    stored[1].stamp = 5;
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE | 1;
    game->sim_tick = 158;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 0, window, samples
    );
    OA_CHECK(words[0] != 0x77777777u);

    std::fill(words.begin(), words.end(), 0x77777777u);
    move_class.near_tick = 150;
    move_class.far_tick = 0;
    stored[1].stamp = 5;
    motion.stamp = 150;
    game->sim_tick = 160;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 0, window, samples
    );
    OA_CHECK(words[0] == 0x77777777u);

    std::fill(words.begin(), words.end(), 0x77777777u);
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    stored[1].stamp = 0;
    move_class.near_tick = 0;
    move_class.far_tick = 0;
    motion.stamp = 50;
    game->sim_tick = 20;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 0, window, samples
    );
    OA_CHECK(words[0] == 0x77777777u);

    std::fill(words.begin(), words.end(), 0x77777777u);
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE | 1;
    units[1].cell[0] = 1;
    units[1].cell[1] = 1;
    units[1].footprint_x = 2;
    units[1].footprint_z = 2;
    stored[1].stamp = 5;
    move_class.near_tick = 0;
    move_class.far_tick = 0;
    motion.stamp = 200;
    game->sim_tick = 155;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 0, window, samples
    );
    OA_CHECK(cell_nibble(words, 4, 2, 2) == 2);

    std::array<MovementClass, 32> classes{};
    classes[0].near_tick = 5;
    classes[0].noted_unit = 9;
    arm_window_class(classes[31]);
    samples.grids[31] = grid;
    classes[31].near_tick = 5;
    classes[31].noted_unit = 3;
    KingdomsUnit stamped_slots[1]{};
    KingdomsUnit& stamped = stamped_slots[0];
    stamped.motion = 1;
    stamped.flags = 1;
    Motion stamp{};
    stamp.stamp = 0;
    const UnitWindow stamped_window{stamped_slots, &stamped_slots[0]};
    game->sim_tick = 9;
    std::fill(words.begin(), words.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_stamp_unit_on_class_grids(
        classes, stamped, &stamp, *game, stamped_window, samples
    );
    OA_CHECK(stamp.stamp == 9);
    OA_CHECK(words[0] != 0x77777777u);
    classes[31].noted_unit = 0;
    stamp.stamp = 0;
    std::fill(words.begin(), words.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_stamp_unit_on_class_grids(
        classes, stamped, &stamp, *game, stamped_window, samples
    );
    OA_CHECK(words[0] == 0x77777777u);
    classes[31].noted_unit = 1;
    classes[31].near_tick = 5;
    stamp.stamp = 5;
    std::fill(words.begin(), words.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_stamp_unit_on_class_grids(
        classes, stamped, &stamp, *game, stamped_window, samples
    );
    OA_CHECK(words[0] == 0x77777777u);
    stamp.stamp = 4;
    std::fill(words.begin(), words.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_stamp_unit_on_class_grids(
        classes, stamped, &stamp, *game, stamped_window, samples
    );
    OA_CHECK(words[0] != 0x77777777u);

    std::fill(words.begin(), words.end(), 0x77777777u);
    KingdomsUnit stale{};
    stale.flags = OA_KINGDOMS_UNIT_ALIVE | 1;
    stale.motion = 1;
    Motion stale_motion{};
    stale_motion.stamp = 5;
    move_class.noted_unit = 8;
    move_class.near_tick = 5;
    move_class.far_tick = 1;
    oa::kingdoms::sim::movement::sim_restamp_stale_unit(move_class, grid, &stale, &stale_motion);
    OA_CHECK(move_class.noted_unit == 0);
    OA_CHECK(words[0] == 0x77777777u);

    std::fill(words.begin(), words.end(), 0x77777777u);
    stale_motion.stamp = 4;
    move_class.near_tick = 10;
    move_class.far_tick = 4;
    stale.cell[0] = 1;
    stale.cell[1] = 1;
    stale.footprint_x = 2;
    stale.footprint_z = 2;
    oa::kingdoms::sim::movement::sim_restamp_stale_unit(move_class, grid, &stale, &stale_motion);
    OA_CHECK(cell_nibble(words, 4, 2, 2) == 2);

    std::fill(words.begin(), words.end(), 0x77777777u);
    stale.flags = 0;
    stale_motion.stamp = 0;
    move_class.near_tick = 10;
    oa::kingdoms::sim::movement::sim_restamp_stale_unit(move_class, grid, &stale, &stale_motion);
    OA_CHECK(words[0] == 0x77777777u);
    OA_CHECK(cell_nibble(words, 4, 2, 2) == 7);

    move_class.noted_unit = 8;
    oa::kingdoms::sim::movement::sim_restamp_stale_unit(move_class, grid, nullptr, nullptr);
    OA_CHECK(move_class.noted_unit == 0);

    KingdomsUnit outside{};
    outside.motion = 1;
    outside.flags = 1;
    const UnitWindow closed{};
    game->sim_tick = 10;
    std::vector<KingdomsUnit> quiet(1);
    Motion quiet_motion{};
    std::vector<Motion*> quiet_view{&quiet_motion};
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, outside, quiet_motion, quiet, quiet_view, *game, 1, closed, samples
    );
    OA_CHECK(move_class.noted_unit == 0);

    KingdomsUnit hole_units[1]{};
    hole_units[0].motion = 1;
    hole_units[0].flags = 1;
    const UnitWindow hole{nullptr, &hole_units[0]};
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, hole_units[0], quiet_motion, quiet, quiet_view, *game, 1, hole, samples
    );
    OA_CHECK(move_class.noted_unit == 0);

    KingdomsUnit head_units[2]{};
    head_units[0].motion = 1;
    head_units[0].flags = 1;
    const UnitWindow head{head_units, &head_units[1]};
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, head_units[0], quiet_motion, quiet, quiet_view, *game, 1, head, samples
    );
    OA_CHECK(move_class.noted_unit == 0);
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, head_units[1], quiet_motion, quiet, quiet_view, *game, 1, head, samples
    );
    OA_CHECK(move_class.noted_unit == 1u);
}

void check_bad_depth_copy() {
    const char text[] = "[CLASS0]{name=X; maxwaterdepth=40; maxslope=10; maxwaterslope=255;}";
    oa::formats::tdf::Document document;
    oa::formats::tdf::document_init(&document);
    OA_CHECK(oa::formats::tdf::parse_text(&document, text, sizeof text - 1, true, nullptr));
    const oa::formats::tdf::Block* block = oa::formats::tdf::find_child(document.root, "CLASS0");
    MovementClass record{};
    std::memset(record.carried, 0x5a, sizeof record.carried);
    std::memset(record.kept, 0x5a, sizeof record.kept);
    record.bad_max_water_depth = 111;
    record.max_water_depth = 10000;
    record.min_water_depth = -10000;
    record.max_slope = 255;
    record.max_water_slope = 255;
    record.noted_unit = 0x5a5a5a5au;
    record.near_tick = 0x5a5a5a5au;
    record.far_tick = 0x5a5a5a5au;
    oa::kingdoms::data::defs_movement::load_limits(&record, block);
    OA_CHECK(record.max_water_depth == 40);
    OA_CHECK(record.bad_max_water_depth == 40);
    OA_CHECK(record.noted_unit == 0 && record.near_tick == 0 && record.far_tick == 0);
    OA_CHECK(record.carried[0] == 0x5a && record.kept[0] == 0x5a);
    oa::formats::tdf::document_free(&document);
}

} // namespace

int main() {
    check_mode();
    check_percents();
    check_move_rate();
    check_init_motion();
    check_step_and_flyer();
    check_carried_and_ground();
    check_recorded_carries();
    check_classes();
    check_windows();
    check_bad_depth_copy();
#ifndef _WIN32
    g_motion = {};
    g_unit = {};
    g_def = {};
    expect_program_end("not implemented: send_activity\n", call_unset_send);
    expect_program_end("sim_damp_and_bank: missing definition\n", call_stop_mode);
    expect_program_end("sim_damp_and_bank: missing definition\n", call_damp);
    expect_program_end("sim_step_flyer_velocity: missing navigator\n", call_flyer);
    expect_program_end("sim_step_carried_or_ground: missing seat\n", call_ground_block);
    expect_program_end(
        "sim_step_carried_or_ground: missing carrier motion\n", call_missing_carrier_motion
    );
    expect_program_end("sim_init_motion: missing seat\n", call_missing_seat);
    expect_program_end("sim_alloc_class_grid: missing class_grid\n", call_short_grid);
    expect_program_end("sim_speed_percent: missing motion\n", call_missing_motion);
    expect_program_end("sim_speed_percent: missing definition\n", call_missing_definition);
    expect_program_end("sim_lower_class_rect: missing class_grid\n", call_bad_nibble);
    expect_program_end("sim_step_motion: missing navigator\n", call_missing_navigator);
    expect_program_end(
        "sim_stamp_unit_on_class_grids: missing motion\n", call_stamp_missing_motion
    );
    expect_program_end("sim_advance_class_windows: missing motion\n", call_advance_size);
    expect_program_end("sim_advance_class_windows: missing motion\n", call_advance_cursor);
    expect_program_end("sim_advance_class_windows: missing motion\n", call_advance_walk_null);
    expect_program_end("sim_advance_class_windows: missing motion\n", call_advance_far_null);
    expect_program_end("sim_restamp_stale_unit: missing motion\n", call_restamp_missing_motion);
#endif
    return oa::test::check_exit_status();
}
