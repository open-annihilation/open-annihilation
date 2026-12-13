// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat sight grids, goal return, footprint grades, chain marks, and order
// sounds. Expected values are literals.

#include "oa/kingdoms/sim/orders/seat_grids.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::FootprintGrade;
using oa::kingdoms::sim::orders::OrderGoal;
using oa::kingdoms::sim::orders::OrderGoalPool;
using oa::kingdoms::sim::orders::OrderSoundHooks;
using oa::kingdoms::sim::orders::SeatGridHooks;
using oa::kingdoms::sim::orders::map_grade_footprint_occupants;
using oa::kingdoms::sim::orders::seat_grids_not_implemented;
using oa::kingdoms::sim::orders::sim_chain_misses_mark;
using oa::kingdoms::sim::orders::sim_free_goal;
using oa::kingdoms::sim::orders::sim_free_seat_grids;
using oa::kingdoms::sim::orders::sim_init_seat_grids;
using oa::kingdoms::sim::orders::sim_play_order_sound;
using oa::kingdoms::sim::orders::sim_release_goal;
using oa::kingdoms::sim::orders::sim_store_goal;
using oa::kingdoms::sim::orders::sim_store_goal_down;

namespace {

constexpr int k_alloc = 1;
constexpr int k_init = 2;
constexpr int k_fill = 3;
constexpr int k_free_squads = 4;
constexpr int k_release = 5;
constexpr int k_free_orders = 6;
constexpr int k_play = 7;

struct Log {
    int n = 0;
    int kind[16]{};
    int32_t a[16]{};
    int32_t b[16]{};
    char name[16][16]{};
};

Log* logp = nullptr;

void remember(int kind, int32_t a, int32_t b, const char* name) {
    OA_CHECK(logp->n < 16);
    const int at = logp->n++;
    logp->kind[at] = kind;
    logp->a[at] = a;
    logp->b[at] = b;
    if (name != nullptr)
        std::snprintf(logp->name[at], sizeof logp->name[at], "%s", name);
}

void on_alloc(void* context, KingdomsPlayer& seat) {
    remember(k_alloc, static_cast<int32_t>(seat.index), 0, nullptr);
    seat.squads = 8;
    (void)context;
}

oa_ref32 on_init(void* context, KingdomsPlayer& seat) {
    remember(k_init, static_cast<int32_t>(seat.index), 0, nullptr);
    (void)context;
    return 44;
}

void on_fill(void* context, uint8_t seat_index) {
    remember(k_fill, seat_index, 0, nullptr);
    (void)context;
}

void on_free_squads(void* context, KingdomsPlayer& seat) {
    remember(
        k_free_squads, static_cast<int32_t>(seat.index), static_cast<int32_t>(seat.squads), nullptr
    );
    seat.squads = 0;
    (void)context;
}

void on_release(void* context, uint8_t seat_index) {
    remember(k_release, seat_index, 0, nullptr);
    (void)context;
}

void on_free_orders(void* context, oa_ref32 orders) {
    remember(k_free_orders, static_cast<int32_t>(orders), 0, nullptr);
    (void)context;
}

void on_play(void* context, int32_t sound_class, const char* name, int32_t mode, int32_t volume) {
    remember(k_play, sound_class, volume, name);
    logp->a[logp->n - 1] = sound_class;
    logp->b[logp->n - 1] = mode;
    logp->kind[logp->n - 1] = volume;
    (void)context;
}

SeatGridHooks grid_hooks() {
    SeatGridHooks hooks{};
    hooks.alloc_squads = on_alloc;
    hooks.free_squads = on_free_squads;
    hooks.init_seat_orders = on_init;
    hooks.free_seat_orders = on_free_orders;
    hooks.fill_build_picture = on_fill;
    hooks.release_build_picture = on_release;
    return hooks;
}

KingdomsGame& fresh_game() {
    static KingdomsGame stored;
    stored = KingdomsGame{};
    return stored;
}

void check_names() {
    std::printf("not implemented %zu\n", seat_grids_not_implemented.size());
    OA_CHECK(seat_grids_not_implemented.size() == 0);
    OA_CHECK(sizeof(OrderGoal) == 76);
}

void check_goal_store() {
    std::printf("goal store\n");
    OrderGoalPool pool{};
    pool.count = 3;
    pool.slots[2] = 1;
    sim_store_goal_down(pool, 9);
    OA_CHECK(pool.count == 2);
    OA_CHECK(pool.slots[2] == 9);
    sim_store_goal(pool, 4);
    OA_CHECK(pool.count == 1);
    OA_CHECK(pool.slots[1] == 4);

    pool.count = 1000;
    sim_store_goal(pool, 6);
    OA_CHECK(pool.count == 999);
    OA_CHECK(pool.slots[999] == 6);

    OrderGoal goal{};
    goal.buffer = 5;
    goal.list_begin = 6;
    goal.list_end = 7;
    goal.kind = 8;
    goal.carried[0] = 3;
    pool.count = 3;
    OA_CHECK(sim_free_goal(goal, 11, 1, pool) == &goal);
    OA_CHECK(goal.buffer == 0);
    OA_CHECK(goal.list_begin == 0);
    OA_CHECK(goal.list_end == 0);
    OA_CHECK(goal.kind == 1);
    OA_CHECK(goal.carried[0] == 3);
    OA_CHECK(pool.count == 2);
    OA_CHECK(pool.slots[2] == 11);

    goal.buffer = 5;
    goal.list_begin = 6;
    goal.list_end = 7;
    const int32_t held = pool.count;
    OA_CHECK(sim_free_goal(goal, 11, 2, pool) == &goal);
    OA_CHECK(goal.buffer == 0);
    OA_CHECK(goal.kind == 1);
    OA_CHECK(pool.count == held);

    goal.buffer = 5;
    goal.list_begin = 6;
    goal.list_end = 7;
    OA_CHECK(sim_release_goal(goal, 12, 1, pool) == &goal);
    OA_CHECK(goal.buffer == 5);
    OA_CHECK(goal.list_begin == 6);
    OA_CHECK(goal.list_end == 7);
    OA_CHECK(goal.kind == 1);
    OA_CHECK(pool.count == held - 1);
    OA_CHECK(pool.slots[held - 1] == 12);

    goal.buffer = 5;
    const int32_t after = pool.count;
    sim_release_goal(goal, 12, 0x80, pool);
    OA_CHECK(goal.buffer == 5);
    OA_CHECK(goal.kind == 1);
    OA_CHECK(pool.count == after);

    goal.buffer = 9;
    sim_free_goal(goal, 3, 0x81, pool);
    OA_CHECK(goal.buffer == 0);
    OA_CHECK(pool.slots[pool.count] == 3);
}

void check_chain() {
    std::printf("chain mark\n");
    KingdomsUnit units[4]{};
    units[1].attach_piece = 5;
    units[1].chain_next = 2;
    units[2].attach_piece = 4;
    units[2].chain_next = 3;
    units[3].attach_piece = -1;
    KingdomsUnit unit{};
    unit.carrier = 1;
    unit.chain = 1;
    OA_CHECK(sim_chain_misses_mark(unit, 5, units) == 0);
    unit.carrier = 0;
    unit.chain = 0;
    OA_CHECK(sim_chain_misses_mark(unit, 5, units) == 1);
    unit.chain = 1;
    OA_CHECK(sim_chain_misses_mark(unit, 5, units) == 0);
    OA_CHECK(sim_chain_misses_mark(unit, 4, units) == 0);
    OA_CHECK(sim_chain_misses_mark(unit, -1, units) == 0);
    OA_CHECK(sim_chain_misses_mark(unit, 255, units) == 1);
    OA_CHECK(sim_chain_misses_mark(unit, 9, units) == 1);
    units[1].chain_next = 0;
    OA_CHECK(sim_chain_misses_mark(unit, 4, units) == 1);
}

void expect_play(
    int32_t command,
    int32_t voice,
    int32_t override_class,
    uint32_t def_class,
    const char* name,
    int32_t sound
) {
    Log log{};
    logp = &log;
    KingdomsUnitDef defs[1]{};
    defs[0].sound_class = def_class;
    KingdomsUnit unit{};
    unit.def = 0;
    OrderSoundHooks hooks{};
    hooks.play_named_sound = on_play;
    sim_play_order_sound(unit, command, override_class, voice, defs, hooks);
    OA_CHECK(log.n == 1);
    OA_CHECK(std::strcmp(log.name[0], name) == 0);
    OA_CHECK(log.a[0] == sound);
    OA_CHECK(log.b[0] == 7);
    OA_CHECK(log.kind[0] == 127);
}

void check_sound() {
    std::printf("order sound\n");
    expect_play(1, 1, -1, 3, "attack", 3);
    expect_play(2, 1, -1, 3, "attack", 3);
    expect_play(5, 1, -1, 3, "guard", 3);
    expect_play(6, 1, -1, 3, "guard", 3);
    expect_play(7, 1, -1, 3, "patrol", 3);
    expect_play(14, 1, -1, 3, "move", 3);
    expect_play(15, 1, -1, 3, "select", 3);
    expect_play(0, 1, -1, 3, "default", 3);
    expect_play(3, 1, -1, 3, "default", 3);
    expect_play(4, 1, -1, 3, "default", 3);
    expect_play(8, 1, -1, 3, "default", 3);
    expect_play(13, 1, -1, 3, "default", 3);
    expect_play(16, 1, -1, 3, "default", 3);
    expect_play(1, 0, -1, 3, "default", 3);
    expect_play(1, 1, 4, 3, "attack", 4);
    expect_play(1, 1, -1, 0, "attack", 0);

    Log log{};
    logp = &log;
    KingdomsUnitDef defs[1]{};
    defs[0].sound_class = 0xffffffffu;
    KingdomsUnit unit{};
    OrderSoundHooks hooks{};
    hooks.play_named_sound = on_play;
    sim_play_order_sound(unit, 1, -1, 1, defs, hooks);
    OA_CHECK(log.n == 0);
    hooks.play_named_sound = nullptr;
    sim_play_order_sound(unit, 1, -1, 1, defs, hooks);
    OA_CHECK(log.n == 0);
}

void check_init_free() {
    std::printf("seat grids\n");
    Log log{};
    logp = &log;
    KingdomsGame& game = fresh_game();
    game.sim_tick = 42;
    game.map_tiles_x = 5;
    game.map_tiles_y = 3;
    KingdomsPlayer& seat = game.players[0];
    seat.occupied = 0;
    seat.status = 3;
    seat.index = 4;
    seat.pos_a = 9;
    seat.pos_b = 8;
    seat.pos_c = 7;
    seat.schedule_tick = 1;
    seat.block_after_schedule_tick[0] = 0x11;
    seat.block_after_schedule_tick[1] = 0x22;
    seat.block_after_schedule_tick[2] = 0x33;
    seat.block_after_schedule_tick[3] = 0x44;
    uint8_t grid[8];
    std::memset(grid, 0xab, sizeof grid);
    sim_init_seat_grids(seat, game, grid, 8, grid_hooks());
    OA_CHECK(seat.schedule_tick == 42);
    OA_CHECK(seat.block_after_schedule_tick[0] == 0x11);
    OA_CHECK(seat.block_after_schedule_tick[1] == 0x22);
    OA_CHECK(seat.block_after_schedule_tick[2] == 0x33);
    OA_CHECK(seat.block_after_schedule_tick[3] == 0x44);
    OA_CHECK(seat.pos_a == 0);
    OA_CHECK(seat.pos_b == 0);
    OA_CHECK(seat.pos_c == 0);
    OA_CHECK(seat.los_pitch == 2);
    OA_CHECK(seat.los_rows == 1);
    OA_CHECK(seat.los_size == 8);
    OA_CHECK(seat.los_bytes == 1);
    OA_CHECK(seat.squads == 8);
    OA_CHECK(seat.squad_group == 44);
    for (uint8_t byte : grid)
        OA_CHECK(byte == 0);
    OA_CHECK(log.n == 3);
    OA_CHECK(log.kind[0] == k_alloc);
    OA_CHECK(log.kind[1] == k_init);
    OA_CHECK(log.kind[2] == k_fill);
    OA_CHECK(log.a[2] == 4);

    log = {};
    seat.occupied = 1;
    seat.status = 3;
    seat.squad_group = 0;
    seat.squads = 0;
    sim_init_seat_grids(seat, game, grid, 8, grid_hooks());
    OA_CHECK(log.n == 1);
    OA_CHECK(log.kind[0] == k_alloc);
    OA_CHECK(seat.squad_group == 0);
    OA_CHECK(seat.squads == 8);

    log = {};
    seat.occupied = 1;
    seat.status = 2;
    seat.squad_group = 0;
    sim_init_seat_grids(seat, game, grid, 8, grid_hooks());
    OA_CHECK(log.n == 3);
    OA_CHECK(seat.squad_group == 44);

    game.map_tiles_x = 0;
    game.map_tiles_y = 0;
    log = {};
    seat.squad_group = 0;
    seat.occupied = 1;
    seat.status = 3;
    sim_init_seat_grids(seat, game, nullptr, 0, grid_hooks());
    OA_CHECK(seat.los_pitch == 0);
    OA_CHECK(seat.los_rows == 0);
    OA_CHECK(seat.los_size == 0);
    OA_CHECK(seat.los_bytes == 0);

    game.map_tiles_x = 16;
    game.map_tiles_y = 2;
    uint8_t wide[8];
    std::memset(wide, 0xcd, sizeof wide);
    seat.occupied = 1;
    seat.status = 3;
    sim_init_seat_grids(seat, game, wide, 8, grid_hooks());
    OA_CHECK(seat.los_pitch == 8);
    OA_CHECK(seat.los_rows == 1);
    OA_CHECK(seat.los_size == 8);
    OA_CHECK(wide[7] == 0);

    game.map_tiles_x = 18;
    game.map_tiles_y = 2;
    uint8_t rounded[16];
    std::memset(rounded, 0xef, sizeof rounded);
    sim_init_seat_grids(seat, game, rounded, 16, grid_hooks());
    OA_CHECK(seat.los_pitch == 9);
    OA_CHECK(seat.los_size == 16);
    OA_CHECK(rounded[15] == 0);

    KingdomsGame& match = fresh_game();
    for (int i = 0; i < 11; ++i) {
        match.players[i].index = static_cast<uint8_t>(i);
        match.players[i].los_pitch = 3;
        match.players[i].los_rows = 4;
        match.players[i].los_size = 5;
        match.players[i].los_bytes = 1;
        match.players[i].schedule_tick = 70;
        match.players[i].pos_a = 6;
        match.players[i].squads = 2;
    }
    match.players[0].squad_group = 15;
    match.players[0].float_object = 7;
    match.players[10].squad_group = 16;
    match.players[10].float_object = 8;
    match.players[1].squad_group = 0;
    match.players[1].float_object = 0;
    log = {};
    sim_free_seat_grids(match, grid_hooks());
    OA_CHECK(match.players[0].los_pitch == 0);
    OA_CHECK(match.players[0].los_rows == 0);
    OA_CHECK(match.players[0].los_size == 0);
    OA_CHECK(match.players[0].los_bytes == 0);
    OA_CHECK(match.players[0].squad_group == 0);
    OA_CHECK(match.players[0].squads == 0);
    OA_CHECK(match.players[0].float_object == 0);
    OA_CHECK(match.players[0].schedule_tick == 70);
    OA_CHECK(match.players[0].pos_a == 6);
    OA_CHECK(match.players[10].los_pitch == 0);
    OA_CHECK(match.players[10].squad_group == 0);
    OA_CHECK(match.players[10].float_object == 0);
    OA_CHECK(match.players[10].schedule_tick == 70);
    OA_CHECK(log.n == 15);
    OA_CHECK(log.kind[0] == k_free_squads);
    OA_CHECK(log.kind[1] == k_release);
    OA_CHECK(log.a[1] == 0);
    OA_CHECK(log.kind[2] == k_free_orders);
    OA_CHECK(log.a[2] == 15);
    OA_CHECK(log.kind[3] == k_free_squads);
    OA_CHECK(log.a[3] == 1);
    OA_CHECK(log.kind[12] == k_free_squads);
    OA_CHECK(log.a[12] == 10);
    OA_CHECK(log.kind[13] == k_release);
    OA_CHECK(log.a[13] == 10);
    OA_CHECK(log.kind[14] == k_free_orders);
    OA_CHECK(log.a[14] == 16);
}

struct GradeEnv {
    KingdomsGame* game = nullptr;
    KingdomsUnitDef def{};
    MapPlot plots[16]{};
    KingdomsFeature features[2]{};
    KingdomsUnit units[6]{};
    KingdomsUnitDef occupant_defs[2]{};
    MovementClass classes[1]{};
    uint16_t ordinary[4]{};
    uint16_t gates[4]{};
    FootprintGrade result{};
};

void arm_def(KingdomsUnitDef& def) {
    def.bmcode = 1;
    def.footprint_x = 1;
    def.footprint_z = 1;
    def.max_water_depth = 5;
    def.min_water_depth = -1;
    def.bad_max_water_depth = 0;
    def.bad_min_water_depth = 0;
    def.max_slope = 2;
    def.max_water_slope = 2;
    def.movement_class = 0;
}

void flat_plot(MapPlot& plot) {
    plot.low_height = 20;
    plot.high_height = 20;
    plot.feature = 0xffff;
    plot.marks = 0x8000;
}

GradeEnv& grade_env() {
    static GradeEnv env;
    env = GradeEnv{};
    static KingdomsGame stored;
    stored = KingdomsGame{};
    stored.map_tiles_x = 4;
    stored.map_tiles_y = 4;
    stored.sea_level = 20;
    stored.feature_def_count = 1;
    env.game = &stored;
    arm_def(env.def);
    for (MapPlot& plot : env.plots)
        flat_plot(plot);
    env.result.occupants.slots = env.ordinary;
    env.result.occupants.capacity = 4;
    env.result.occupants.count = 4;
    env.result.gate_occupants.slots = env.gates;
    env.result.gate_occupants.capacity = 4;
    env.result.gate_occupants.count = 4;
    return env;
}

int32_t grade_at(GradeEnv& env, int32_t packed, int32_t mode) {
    return map_grade_footprint_occupants(
        env.def,
        9,
        packed,
        mode,
        env.result,
        *env.game,
        env.plots,
        env.features,
        env.units,
        env.occupant_defs,
        env.classes
    );
}

void check_grade() {
    std::printf("footprint grade\n");
    GradeEnv& env = grade_env();
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
    OA_CHECK(env.result.grade == 7);
    OA_CHECK(env.result.occupants.count == 0);
    OA_CHECK(env.result.gate_occupants.count == 0);

    env = grade_env();
    env.plots[5].marks = 0;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 6);

    env = grade_env();
    OA_CHECK(grade_at(env, 0x0000ffff, 1) == -1);
    OA_CHECK(env.result.occupants.count == 0);
    OA_CHECK(grade_at(env, 0x0000ffff, 2) == 7);

    env = grade_env();
    env.def.bmcode = 0;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);
    env.def.bmcode = 1;
    env.features[0].flags = 0x20;
    env.plots[5].feature = 0;
    OA_CHECK(grade_at(env, 0x00010001, 2) == 7);

    env = grade_env();
    env.features[0].flags = 0x20;
    env.plots[5].feature = 0;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);

    env = grade_env();
    env.game->feature_def_count = 2;
    env.plots[5].feature = 3;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);

    env = grade_env();
    env.plots[5].feature = 0xfffd;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);

    env = grade_env();
    env.plots[5].feature = 0xfffe;
    env.plots[5].back_x = 0;
    env.plots[5].back_z = 0;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);

    env = grade_env();
    env.features[0].flags = 0x20;
    env.plots[4].feature = 0;
    env.plots[5].feature = 0xfffe;
    env.plots[5].back_x = 1;
    env.plots[5].back_z = 0;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);

    env = grade_env();
    env.plots[4].feature = 0xffff;
    env.plots[5].feature = 0xfffe;
    env.plots[5].back_x = 1;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);

    env = grade_env();
    env.plots[5].low_height = 14;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);
    env = grade_env();
    env.plots[5].high_height = 22;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);

    env = grade_env();
    env.plots[5].high_height = 24;
    env.def.max_slope = 2;
    env.def.min_water_depth = -10;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);

    env = grade_env();
    env.plots[5].low_height = 10;
    env.plots[5].high_height = 13;
    env.def.max_water_slope = 1;
    env.def.max_water_depth = 15;
    env.def.min_water_depth = -10;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);

    env = grade_env();
    env.classes[0].bad_slope = 3;
    env.def.movement_class = 1;
    env.def.max_slope = 10;
    env.def.bad_min_water_depth = -4;
    env.plots[5].high_height = 24;
    env.def.min_water_depth = -10;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 4);

    env = grade_env();
    env.def.movement_class = 0;
    env.def.max_slope = 10;
    env.def.bad_min_water_depth = 0;
    env.plots[5].high_height = 22;
    env.def.min_water_depth = -10;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 4);

    env = grade_env();
    env.def.movement_class = 0;
    env.plots[5].low_height = 10;
    env.plots[5].high_height = 10;
    env.def.max_water_depth = 15;
    env.def.min_water_depth = -10;
    env.def.max_water_slope = 5;
    env.def.bad_min_water_depth = 15;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 4);

    env = grade_env();
    env.classes[0].bad_water_slope = 0;
    env.def.movement_class = 1;
    env.def.bad_max_water_depth = 10;
    env.plots[5].low_height = 10;
    env.plots[5].high_height = 12;
    env.def.max_water_depth = 15;
    env.def.min_water_depth = -10;
    env.def.max_water_slope = 5;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 4);

    env = grade_env();
    env.units[2].flags = 0x01000000u;
    env.units[2].slot_index = 2;
    env.units[2].def = 0;
    env.plots[5].ground_unit = 2;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
    OA_CHECK(env.result.occupants.count == 1);
    OA_CHECK(env.result.occupants.slots[0] == 2);
    OA_CHECK(env.result.gate_occupants.count == 0);

    env = grade_env();
    env.units[2].flags = 0x01000000u;
    env.units[2].slot_index = 2;
    env.plots[5].ground_unit = 2;
    env.plots[5].marks = 0x2000 | 0x8000;
    env.occupant_defs[0].capability_flags = 0x40000000u;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
    OA_CHECK(env.result.occupants.count == 0);
    OA_CHECK(env.result.gate_occupants.count == 1);
    OA_CHECK(env.result.gate_occupants.slots[0] == 2);

    env = grade_env();
    env.units[2].flags = 0x01000000u;
    env.units[2].slot_index = 2;
    env.plots[5].ground_unit = 2;
    env.plots[5].marks = 0x8000 | 0x0001;
    env.occupant_defs[0].capability_flags = 0x40000000u;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
    OA_CHECK(env.result.occupants.count == 1);
    OA_CHECK(env.result.gate_occupants.count == 0);

    env = grade_env();
    env.units[2].flags = 0x01000000u;
    env.units[2].slot_index = 2;
    env.plots[5].ground_unit = 2;
    env.plots[5].marks = 0x2000;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 6);
    OA_CHECK(env.result.occupants.count == 1);
    OA_CHECK(env.result.gate_occupants.count == 0);

    env = grade_env();
    env.units[2].flags = 0x01000000u;
    env.units[2].slot_index = 2;
    env.plots[5].ground_unit = 2;
    OA_CHECK(
        map_grade_footprint_occupants(
            env.def,
            2,
            0x00010001,
            1,
            env.result,
            *env.game,
            env.plots,
            env.features,
            env.units,
            env.occupant_defs,
            env.classes
        ) == 7
    );
    OA_CHECK(env.result.occupants.count == 0);

    env = grade_env();
    env.units[2].flags = 0;
    env.units[2].slot_index = 2;
    env.plots[5].ground_unit = 2;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
    OA_CHECK(env.result.occupants.count == 0);

    env = grade_env();
    env.plots[5].ground_unit = 0;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
    OA_CHECK(env.result.occupants.count == 0);

    env = grade_env();
    env.def.footprint_x = 2;
    env.units[5].flags = 0x01000000u;
    env.units[5].slot_index = 5;
    env.units[2].flags = 0x01000000u;
    env.units[2].slot_index = 2;
    env.plots[5].ground_unit = 5;
    env.plots[6].ground_unit = 2;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
    OA_CHECK(env.result.occupants.count == 2);
    OA_CHECK(env.result.occupants.slots[0] == 2);
    OA_CHECK(env.result.occupants.slots[1] == 5);

    env = grade_env();
    env.def.footprint_x = 2;
    env.units[2].flags = 0x01000000u;
    env.units[2].slot_index = 2;
    env.plots[5].ground_unit = 2;
    env.plots[6].ground_unit = 2;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
    OA_CHECK(env.result.occupants.count == 1);
    env.result.occupants.allow_duplicates = 1;
    env.result.occupants.count = 4;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
    OA_CHECK(env.result.occupants.count == 2);
    OA_CHECK(env.result.occupants.slots[0] == 2);
    OA_CHECK(env.result.occupants.slots[1] == 2);

    env = grade_env();
    env.def.footprint_x = 2;
    env.units[2].flags = 0x01000000u;
    env.units[2].slot_index = 2;
    env.plots[5].ground_unit = 2;
    env.features[0].flags = 0x20;
    env.plots[6].feature = 0;
    env.plots[6].ground_unit = 3;
    env.units[3].flags = 0x01000000u;
    env.units[3].slot_index = 3;
    OA_CHECK(grade_at(env, 0x00010001, 1) == -1);
    OA_CHECK(env.result.occupants.count == 1);
    OA_CHECK(env.result.occupants.slots[0] == 2);

    env = grade_env();
    env.def.footprint_x = 0;
    env.features[0].flags = 0x20;
    env.plots[0].feature = 0;
    OA_CHECK(grade_at(env, 0, 1) == 7);

    env = grade_env();
    env.features[0].flags = 0x20;
    env.plots[9].feature = 0;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);

    env = grade_env();
    env.plots[5].low_height = 22;
    env.plots[5].high_height = 20;
    env.def.max_slope = 1;
    OA_CHECK(grade_at(env, 0x00010001, 1) == 7);
}

#ifndef _WIN32
KingdomsGame* abort_game = nullptr;
KingdomsPlayer* abort_seat = nullptr;
uint8_t* abort_grid = nullptr;
uint32_t abort_capacity = 0;
SeatGridHooks abort_hooks{};
OrderGoalPool* abort_pool = nullptr;
KingdomsUnit* abort_units = nullptr;
GradeEnv* abort_grade = nullptr;

void expect_abort(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    char text[160] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_goal_empty() {
    sim_store_goal_down(*abort_pool, 1);
}

void abort_goal_over() {
    sim_store_goal(*abort_pool, 1);
}

void abort_chain() {
    KingdomsUnit unit{};
    unit.chain = 9;
    (void)sim_chain_misses_mark(unit, 1, std::span<const KingdomsUnit>(abort_units, 2));
}

void abort_short_grid() {
    sim_init_seat_grids(*abort_seat, *abort_game, abort_grid, abort_capacity, abort_hooks);
}

void abort_alloc() {
    SeatGridHooks hooks{};
    sim_init_seat_grids(*abort_seat, *abort_game, abort_grid, abort_capacity, hooks);
}

void abort_sound() {
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    def.sound_class = 1;
    sim_play_order_sound(
        unit, 1, -1, 1, std::span<const KingdomsUnitDef>(&def, 1), OrderSoundHooks{}
    );
}

void abort_full_occupants() {
    abort_grade->result.occupants.capacity = 0;
    abort_grade->units[2].flags = 0x01000000u;
    abort_grade->units[2].slot_index = 2;
    abort_grade->plots[5].ground_unit = 2;
    grade_at(*abort_grade, 0x00010001, 1);
}

void abort_move_class() {
    abort_grade->def.movement_class = 2;
    grade_at(*abort_grade, 0x00010001, 1);
}

void check_aborts() {
    std::printf("ends\n");
    OrderGoalPool pool{};
    pool.count = 0;
    abort_pool = &pool;
    expect_abort("bad index: goal pool\n", abort_goal_empty);
    pool.count = 1001;
    expect_abort("bad index: goal pool\n", abort_goal_over);

    KingdomsUnit units[2]{};
    abort_units = units;
    expect_abort("bad index: carried units\n", abort_chain);

    KingdomsGame& game = fresh_game();
    game.map_tiles_x = 5;
    game.map_tiles_y = 3;
    game.players[0].occupied = 1;
    game.players[0].status = 3;
    uint8_t grid[8]{};
    abort_game = &game;
    abort_seat = &game.players[0];
    abort_grid = grid;
    abort_capacity = 7;
    abort_hooks = grid_hooks();
    expect_abort("list full: line of sight grid\n", abort_short_grid);
    abort_capacity = 8;
    expect_abort("missing call: alloc squads\n", abort_alloc);
    expect_abort("missing call: play named sound\n", abort_sound);

    GradeEnv& env = grade_env();
    abort_grade = &env;
    expect_abort("list full: footprint occupants\n", abort_full_occupants);
    env = grade_env();
    abort_grade = &env;
    expect_abort("bad index: movement classes\n", abort_move_class);
}
#endif

} // namespace

int main() {
    check_names();
    check_goal_store();
    check_chain();
    check_sound();
    check_init_free();
    check_grade();
#ifndef _WIN32
    check_aborts();
#endif
    if (oa::test::failed_checks() == 0) {
        std::printf("seat grids ok\n");
    }
    return oa::test::check_exit_status();
}
