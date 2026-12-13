// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Class grids, motion flags, and one carried or ground step.

#include "oa/kingdoms/sim/movement/class_motion.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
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
using oa::kingdoms::sim::movement::LiveNavigator;
using oa::kingdoms::sim::movement::Motion;
using oa::kingdoms::sim::movement::Navigator;
using oa::kingdoms::sim::movement::NavigatorOffer;
using oa::kingdoms::sim::movement::PiecePose;
using oa::kingdoms::sim::movement::RemotePath;
using oa::kingdoms::sim::movement::UnitLinks;
using oa::kingdoms::sim::movement::UnitWindow;
using oa::kingdoms::sim::movement::VtolNavigator;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::data::defs_movement::MovementTable;

int g_sent_kind = -1;
int g_sent_active = -1;
int g_sends = 0;
int g_move_band = -1;
int g_move_calls = 0;
int g_samples = 0;
int g_released = 0;
uint32_t g_last_release = 0;
int g_aims = 0;
int g_turns = 0;
int g_orders = 0;
int g_steers = 0;
int g_sfx = 0;
int g_steps = 0;
int g_queries = 0;
int g_clears = 0;
int g_links = 0;
int g_pieces = 0;
int g_poses = 0;
std::vector<int32_t> g_phases;
KingdomsUnit* g_aimed = nullptr;
int32_t g_piece[3] = {};
PiecePose g_pose{};

void reset_counts() {
    g_sent_kind = -1;
    g_sent_active = -1;
    g_sends = 0;
    g_move_band = -1;
    g_move_calls = 0;
    g_samples = 0;
    g_released = 0;
    g_last_release = 0;
    g_aims = 0;
    g_turns = 0;
    g_orders = 0;
    g_steers = 0;
    g_sfx = 0;
    g_steps = 0;
    g_queries = 0;
    g_clears = 0;
    g_links = 0;
    g_pieces = 0;
    g_poses = 0;
    g_phases.clear();
}

void on_send(void*, KingdomsUnit&, int32_t kind, int32_t active) {
    ++g_sends;
    g_sent_kind = kind;
    g_sent_active = active;
}

void on_rate(void*, uint32_t, int32_t band) {
    ++g_move_calls;
    g_move_band = band;
}

void on_sample(void*, MovementClass&, uint32_t, uint32_t) {
    ++g_samples;
}

void on_release(void*, uint32_t ref) {
    ++g_released;
    g_last_release = ref;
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

void on_steer(void*, Motion&, KingdomsUnit&) {
    ++g_steers;
}

void on_sfx(void*, KingdomsUnit&) {
    ++g_sfx;
}

void on_aim(void*, void*, int32_t goal[3], int32_t desired[3], uint16_t* heading) {
    ++g_aims;
    goal[0] = g_aimed->pos_x - 65536;
    goal[1] = g_aimed->pos_y;
    goal[2] = g_aimed->pos_z;
    desired[0] = 0;
    desired[1] = 0;
    desired[2] = 0;
    *heading = g_aimed->heading;
}

void on_turn(void*, Motion&, KingdomsUnit&, uint32_t, int32_t) {
    ++g_turns;
}

void on_clear(void*, KingdomsUnit&) {
    ++g_clears;
}

void on_link(void*, KingdomsUnit&) {
    ++g_links;
}

int32_t on_move_open(void*, const KingdomsUnitDef&, uint32_t, uint32_t, int32_t, int32_t) {
    return 1;
}

int32_t* on_piece(void*, int32_t* out, const KingdomsUnit&, int32_t) {
    ++g_pieces;
    out[0] = g_piece[0];
    out[1] = g_piece[1];
    out[2] = g_piece[2];
    return out;
}

PiecePose* on_pose(void*, PiecePose* out, const KingdomsUnit&, int32_t) {
    ++g_poses;
    *out = g_pose;
    return out;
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

void store_ref(MovementClass& move_class, int offset, uint32_t value) {
    std::memcpy(move_class.carried + offset, &value, sizeof value);
}

uint32_t load_carried(const MovementClass& move_class, int offset) {
    uint32_t value = 0;
    std::memcpy(&value, move_class.carried + offset, sizeof value);
    return value;
}

void check_damp() {
    Motion motion{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    KingdomsGame game{};
    motion.damped_x = 0x10000;
    const int32_t still[3] = {};
    oa::kingdoms::sim::movement::sim_damp_and_bank(
        motion, unit, game, links_of(&def, nullptr, nullptr), still
    );
    OA_CHECK(motion.damped_x == 62259);
    OA_CHECK(unit.bank == 0 && unit.pitch == 0);

    Motion both{};
    unit = {};
    def.bank_scale = 65536;
    def.pitch_scale = 65536;
    game.gravity = 1;
    const int32_t delta[3] = {0x10000, 0, 0x20000};
    oa::kingdoms::sim::movement::sim_damp_and_bank(
        both, unit, game, links_of(&def, nullptr, nullptr), delta
    );
    OA_CHECK(unit.bank == 49155);
    OA_CHECK(unit.pitch == 49155);

    Motion gravity{};
    unit = {};
    def.pitch_scale = 0;
    game.gravity = 2;
    const int32_t along[3] = {0x10000, 0, 0};
    oa::kingdoms::sim::movement::sim_damp_and_bank(
        gravity, unit, game, links_of(&def, nullptr, nullptr), along
    );
    OA_CHECK(unit.bank == 49158);
    OA_CHECK(unit.pitch == 0);
}

void check_mode() {
    reset_counts();
    Motion motion{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    KingdomsGame game{};
    ClassMotionHooks hooks{};
    hooks.send_activity = on_send;
    motion.damped_x = 0x10000;
    motion.along = 4;
    oa::kingdoms::sim::movement::sim_set_motion_mode(
        motion, unit, game, links_of(&def, nullptr, nullptr), 1, hooks
    );
    OA_CHECK(motion.along == 0 && motion.speed == 0 && motion.cross == 0 && motion.lateral == 0);
    OA_CHECK(motion.damped_x == 62259);
    OA_CHECK(g_sends == 1 && g_sent_kind == 1 && g_sent_active == 0);
    OA_CHECK((motion.flags & 3) == 1);

    reset_counts();
    motion.flags = 1;
    oa::kingdoms::sim::movement::sim_set_motion_mode(
        motion, unit, game, links_of(&def, nullptr, nullptr), 1, hooks
    );
    OA_CHECK(g_sends == 0);

    reset_counts();
    motion.flags = 1;
    oa::kingdoms::sim::movement::sim_set_motion_mode(
        motion, unit, game, links_of(&def, nullptr, nullptr), 5, hooks
    );
    OA_CHECK(g_sends == 1 && g_sent_kind == 1 && g_sent_active == 1);
    OA_CHECK((motion.flags & 3) == 1);
}

void check_percents() {
    Motion motion{};
    Motion named{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    unit.motion = 1;
    def.max_velocity = 1000;
    motion.along = 106;
    auto links = links_of(&def, nullptr, &named);
    OA_CHECK(oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) == 11);
    motion.along = 200;
    def.max_velocity = 100;
    OA_CHECK(oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) == 100);
    motion.along = 106;
    def.max_velocity = 1000;
    named.flags = 0x800;
    def.road_multiplier = 0x20000;
    OA_CHECK(oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) == 5);
    named.flags = 0x1000;
    def.road_multiplier = 0;
    def.water_multiplier = 0x20000;
    OA_CHECK(oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) == 5);
    motion.flags = 4;
    OA_CHECK(oa::kingdoms::sim::movement::sim_speed_percent(motion, unit, links) == 0);

    motion = {};
    named = {};
    def = {};
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    def.max_velocity = 1000;
    motion.cross = 12452;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == 10
    );
    def.max_velocity = 0x80000;
    motion.cross = 0x20000;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == 50
    );
    def.trait_flags = 0;
    def.max_velocity = 1000;
    motion.cross = -106;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_signed_speed_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == -11
    );

    def.turn_rate = 2;
    def.turn_in_place_rate = 1;
    motion.turn = 1;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == 50
    );
    def.turn_rate = 200;
    def.turn_in_place_rate = 100;
    motion.turn = 50;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == 25
    );
    def.turn_rate = 100;
    def.turn_in_place_rate = 100;
    def.road_multiplier = 0x20000;
    named.flags = 0x800;
    motion.turn = 100;
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_turn_rate_percent(
            motion, unit, links_of(&def, nullptr, &named)
        ) == 50
    );
}

void check_move_rate() {
    reset_counts();
    Motion motion{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    ClassMotionHooks hooks{};
    hooks.move_rate = on_rate;
    unit.motion = 1;
    Motion named{};
    motion.speed = 10;
    def.move_rate_1 = 10;
    def.move_rate_2 = 20;
    oa::kingdoms::sim::movement::sim_set_move_rate(
        motion, unit, links_of(&def, nullptr, &named), hooks
    );
    OA_CHECK(g_move_band == 1);
    OA_CHECK(((unit.flags >> 2) & 3) == 1);

    reset_counts();
    motion.speed = 20;
    oa::kingdoms::sim::movement::sim_set_move_rate(
        motion, unit, links_of(&def, nullptr, &named), hooks
    );
    OA_CHECK(g_move_calls == 1 && g_move_band == 2);
    OA_CHECK(((unit.flags >> 2) & 3) == 2);

    reset_counts();
    motion.speed = 21;
    oa::kingdoms::sim::movement::sim_set_move_rate(
        motion, unit, links_of(&def, nullptr, &named), hooks
    );
    OA_CHECK(g_move_band == 3);

    reset_counts();
    motion.flags = 4;
    oa::kingdoms::sim::movement::sim_set_move_rate(
        motion, unit, links_of(&def, nullptr, &named), hooks
    );
    OA_CHECK(g_move_band == 0 && g_move_calls == 1);
}

void check_init_motion() {
    reset_counts();
    Motion motion{};
    motion.flags = 0xffff;
    motion.moved_tick = 0x11111111u;
    motion.rest_heading = static_cast<int16_t>(0x5a5a);
    motion.started_degrees = 77;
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
    auto& returned = oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window
    );
    OA_CHECK(&returned == &motion);
    OA_CHECK(motion.flags == 0xe001);
    OA_CHECK(motion.moved_tick == 0x11111111u);
    OA_CHECK(motion.rest_heading == static_cast<int16_t>(0x5a5a));
    OA_CHECK(motion.started_degrees == 0);
    OA_CHECK(motion.movement_class == 9);
    OA_CHECK(motion.navigator == 1);
    OA_CHECK(path.kind == 0 && path.goal == 0 && path.unit == 1);
    OA_CHECK(path.point_count == 0 && path.stamp == 0);
    OA_CHECK(path.flags == 0x08);
    OA_CHECK(motion.along == 0 && motion.due == 0 && motion.damped_x == 0);

    reset_counts();
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    unit.pos_x = 42;
    unit.pos_y = 43;
    unit.pos_z = 44;
    unit.heading = 7;
    VtolNavigator flying{};
    flying.next_x = 9;
    flying.next_y = 8;
    flying.next_z = 7;
    flying.heading = 99;
    offer = {};
    offer.vtol = &flying;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window
    );
    OA_CHECK(motion.navigator == 1);
    OA_CHECK(flying.pos_x == 42 && flying.pos_y == 43 && flying.pos_z == 44);
    OA_CHECK(flying.next_x == 0 && flying.next_y == 0 && flying.next_z == 0);
    OA_CHECK(flying.heading == 7);
    OA_CHECK(flying.kind == 0 && flying.unit == 1);

    reset_counts();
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
        motion, unit, links_of(&def, &seat, nullptr), offer, window
    );
    OA_CHECK(motion.navigator == 1);
    OA_CHECK(remote.count == 0 && remote.spare == 0 && remote.copied == 0);
    OA_CHECK(remote.kind == 0 && remote.goal == 0 && remote.unit == 1);

    reset_counts();
    flying.next_x = 9;
    remote.count = 9;
    offer = {};
    offer.vtol = &flying;
    offer.remote = &remote;
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window
    );
    OA_CHECK(motion.navigator == 1);
    OA_CHECK(flying.next_x == 0 && flying.heading == 7);
    OA_CHECK(remote.count == 9);

    reset_counts();
    offer = {};
    remote.count = 9;
    def.trait_flags = 0;
    oa::kingdoms::sim::movement::sim_init_motion(
        motion, unit, links_of(&def, &seat, nullptr), offer, window
    );
    OA_CHECK(motion.navigator == 0);
    OA_CHECK(remote.count == 9);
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
    hooks.accumulate_phase = on_phase;
    hooks.navigator_step = on_step;
    hooks.navigator_query = on_query;
    hooks.steer_toward_goal = on_steer;
    hooks.update_sfx_occupy = on_sfx;
    hooks.move_rate = on_rate;
    LiveNavigator live{};
    int object = 1;
    live.object = &object;
    map::PlotAtHooks plots{};
    map::MapWorld world{};
    map::FootprintHooks footprint{};
    oa::kingdoms::sim::movement::sim_step_motion(
        motion, unit, *game, links_of(&def, &seat, &motion), live, hooks, plots, world, footprint
    );
    OA_CHECK(motion.flags == 0x3801);
    OA_CHECK(g_phases.empty());
    OA_CHECK(g_steps == 1 && g_queries == 1 && g_steers == 1 && g_sfx == 1);

    game->phase_timer.phase_marks = 1;
    game->sim_tick = 5;
    motion.due = 0;
    hooks.navigator_query = on_query_due;
    hooks.orders_when_due = on_orders;
    reset_counts();
    g_phases.clear();
    oa::kingdoms::sim::movement::sim_step_motion(
        motion, unit, *game, links_of(&def, &seat, &motion), live, hooks, plots, world, footprint
    );
    OA_CHECK(g_orders == 1);
    OA_CHECK(g_phases.size() == 6);
    OA_CHECK(g_phases[0] == 0x26 && g_phases[1] == 0x29 && g_phases[2] == 0x29);
    OA_CHECK(g_phases[3] == 0x19 && g_phases[4] == 0x29 && g_phases[5] == 0x28);

    reset_counts();
    g_phases.clear();
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    motion.flags = 1;
    hooks.navigator_aim = on_aim;
    hooks.turn_direction = on_turn;
    g_aimed = &unit;
    oa::kingdoms::sim::movement::sim_step_motion(
        motion, unit, *game, links_of(&def, &seat, &motion), live, hooks, plots, world, footprint
    );
    OA_CHECK(g_phases.size() == 6 && g_phases[5] == 0x27);
    def.trait_flags = 0;

    reset_counts();
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    def.max_velocity = 20000000;
    def.acceleration = 6553600;
    unit.pos_x = 0;
    unit.pos_y = 0;
    unit.pos_z = 0;
    game->altitude_limit = 0;
    game->gravity = 0;
    game->phase_timer.phase_marks = 0;
    motion = {};
    motion.flags = 2;
    motion.navigator = 1;
    unit.motion = 1;
    unit.heading = 0;
    g_aimed = &unit;
    hooks.navigator_aim = on_aim;
    hooks.turn_direction = on_turn;
    oa::kingdoms::sim::movement::sim_step_flyer_velocity(
        motion, unit, *game, links_of(&def, &seat, &motion), live, hooks
    );
    OA_CHECK(g_aims == 1 && g_turns == 1);
    OA_CHECK(motion.along == -327680);
    OA_CHECK(motion.lateral == 0);
    OA_CHECK(motion.speed == 327680);
    OA_CHECK(motion.damped_x == -327680);
    OA_CHECK(unit.bank == 0 && unit.pitch == 0);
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
    hooks.piece_world_position = on_piece;
    hooks.piece_orientation = on_pose;
    g_pose.bank_heading = 0x00030002u;
    g_pose.pitch = 4;
    unit.build_remaining = 0;
    UnitLinks links = links_of(&def, &seat, &motion);
    links.carrier = &carrier;
    map::MapWorld world{};
    map::FootprintHooks footprint{};
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.pos_x == 0x1000 && unit.pos_y == 5 && unit.pos_z == 0x2000);
    OA_CHECK(unit.flags == OA_KINGDOMS_UNIT_ALIVE);
    OA_CHECK(motion.flags == 0xe7fc);
    OA_CHECK(g_poses == 1);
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
    unit = {};
    motion = {};
    def = {};
    unit.pos_x = 0;
    motion.along = 0x100000;
    seat.occupied = 0;
    hooks.clear_footprint_ids = on_clear;
    hooks.link_unit_plot = on_link;
    links = links_of(&def, &seat, &motion);
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.cell[0] == 1 && unit.cell[1] == 0);
    OA_CHECK(unit.pos_x == 0x100000);
    OA_CHECK(unit.flags == 0x4000);
    OA_CHECK(g_clears == 1 && g_links == 1);

    reset_counts();
    unit = {};
    motion = {};
    unit.pos_x = 0;
    motion.along = 0x7ffff;
    links = links_of(&def, &seat, &motion);
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.cell[0] == 0 && unit.pos_x == 0x7ffff);
    OA_CHECK(unit.flags == 0x4000);
    OA_CHECK(g_clears == 0);

    reset_counts();
    unit = {};
    motion = {};
    unit.pos_x = 0;
    motion.along = 0x80000;
    links = links_of(&def, &seat, &motion);
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.cell[0] == 1 && unit.pos_x == 0x80000);
    OA_CHECK(unit.flags == 0x4000);
    OA_CHECK(g_clears == 1 && g_links == 1);

    reset_counts();
    unit.flags = 0;
    motion.along = 0;
    motion.flags = 0;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.flags == 0);
    OA_CHECK(g_clears == 0);

    reset_counts();
    unit = {};
    motion = {};
    motion.flags = 0x000c;
    motion.along = 0x100000;
    motion.speed = 10;
    unit.speed_limit = 10;
    seat.occupied = 1;
    seat.status = 1;
    hooks.test_move_cells = on_move_open;
    links = links_of(&def, &seat, &motion);
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.cell[0] == 1 && unit.pos_x == 0x100000);
    OA_CHECK(motion.flags == 0);
    OA_CHECK(motion.speed == 10);
    OA_CHECK(unit.flags == 0x4000);
    OA_CHECK(g_clears == 1 && g_links == 1);

    reset_counts();
    unit = {};
    motion = {};
    seat.occupied = 0;
    seat.status = 0;
    hooks.test_move_cells = nullptr;
    motion.flags = 4;
    motion.along = 0x100000;
    motion.cross = 5;
    motion.speed = 10;
    unit.speed_limit = 10;
    unit.motion = 1;
    links = links_of(&def, &seat, &motion);
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.pos_x == 0x7ffff);
    OA_CHECK(unit.pos_y == 5);
    OA_CHECK(motion.speed == 2);
    OA_CHECK(motion.cross == 0);
    OA_CHECK(motion.along == 0);
    OA_CHECK(motion.lateral == -2);

    reset_counts();
    unit = {};
    motion = {};
    motion.flags = 8;
    motion.along = 0x100000;
    motion.speed = 10;
    motion.cross = 7;
    unit.speed_limit = 10;
    unit.motion = 1;
    links.motion = &motion;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(motion.speed == 5);
    OA_CHECK(motion.lateral == -5);
    OA_CHECK(motion.cross == 0);

    reset_counts();
    unit = {};
    motion = {};
    motion.flags = 4;
    motion.along = 0x100000;
    motion.speed = 2;
    motion.cross = 7;
    unit.speed_limit = 10;
    unit.motion = 1;
    links = links_of(&def, &seat, &motion);
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(motion.speed == 2);
    OA_CHECK(motion.cross == 7);

    reset_counts();
    unit = {};
    motion = {};
    motion.flags = 8;
    motion.along = 0x80000;
    motion.speed = 1;
    unit.speed_limit = 10;
    unit.motion = 1;
    links.motion = &motion;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.pos_x == 0x7ffff);

    reset_counts();
    unit = {};
    motion = {};
    motion.flags = 4;
    motion.along = -0x100000;
    motion.speed = 1;
    unit.speed_limit = 10;
    unit.motion = 1;
    links.motion = &motion;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(unit.pos_x == static_cast<int32_t>(0xfff80001));

    reset_counts();
    unit = {};
    motion = {};
    motion.flags = 4;
    motion.along = 0x100000;
    motion.speed = 429495730;
    unit.speed_limit = 2147478649;
    unit.motion = 1;
    links.motion = &motion;
    oa::kingdoms::sim::movement::sim_step_carried_or_ground(
        motion, unit, *game, links, hooks, world, footprint
    );
    OA_CHECK(motion.speed == 429495729);
}

void check_classes() {
    oa::kingdoms::sim::movement::PathShoreSample sample{};
    std::fill_n(
        reinterpret_cast<unsigned char*>(&sample), sizeof sample, static_cast<unsigned char>(0x11)
    );
    oa::kingdoms::sim::movement::sim_clear_sample_24(sample);
    OA_CHECK(sample.live == 0);
    OA_CHECK(sample.shores[23].column == 0xffff && sample.shores[23].row == 0xffff);
    OA_CHECK(sample.tile.column == 0xffff && sample.tile.row == 0xffff);

    MovementClass cleared{};
    std::memset(cleared.carried, 0x5a, sizeof cleared.carried);
    oa::kingdoms::sim::movement::sim_clear_movement_class(cleared);
    OA_CHECK(cleared.carried[0] == 0);
    OA_CHECK(cleared.carried[4] == 0 && cleared.carried[5] == 0x5a);
    OA_CHECK(cleared.carried[0x14] == 0 && cleared.carried[0x15] == 0x5a);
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

    reset_counts();
    MovementClass held{};
    held.name = 9;
    std::memcpy(held.kept + 8, "\x04\x00\x00\x00", 4);
    store_ref(held, 0x1ac, 7);
    ClassMotionHooks hooks{};
    hooks.release_block = on_release;
    oa::kingdoms::sim::movement::sim_free_movement_class(held, hooks);
    OA_CHECK(held.name == 9);
    OA_CHECK(load_kept(held, 2) == 4);
    OA_CHECK(load_carried(held, 0x1ac) == 0);
    OA_CHECK(g_released >= 1);

    auto table = std::make_unique<MovementTable>();
    table->classes[31].name = 32;
    std::strcpy(table->names[31], "Last");
    OA_CHECK(
        oa::kingdoms::sim::movement::sim_find_movement_class(*table, "last") == &table->classes[31]
    );
    OA_CHECK(oa::kingdoms::sim::movement::sim_find_movement_class(*table, "nope") == nullptr);

    std::vector<uint32_t> words(3, 0x11111111u);
    ClassGrid grid{words};
    MovementClass sized{};
    oa::kingdoms::sim::movement::sim_alloc_class_grid(sized, 3, 8, grid, hooks);
    OA_CHECK(load_kept(sized, 0) == 3 && load_kept(sized, 1) == 8 && load_kept(sized, 2) == 1);
    OA_CHECK(words[0] == 0x11111111u);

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
    std::fill(full.begin(), full.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(1, 1), pack(2, 2), 1);
    OA_CHECK(full[2] == 0x77774047u);
    std::fill(full.begin(), full.end(), 0x77777777u);
    oa::kingdoms::sim::movement::sim_lower_class_rect(rect, path, pack(0, 0), pack(-1, -1), 0);
    OA_CHECK(full[0] == 0x77777777u);

    reset_counts();
    table->classes[0].name = 3;
    oa::kingdoms::sim::movement::sim_free_movement_classes(*table, hooks);
    OA_CHECK(table->classes[0].name == 0);
    OA_CHECK(table->classes[31].name == 0);
}

void check_windows() {
    reset_counts();
    auto game = std::make_unique<KingdomsGame>();
    MovementClass move_class{};
    move_class.name = 1;
    ClassGrid grid{};
    KingdomsUnit cursor{};
    cursor.slot_index = 4;
    cursor.motion = 1;
    cursor.flags = OA_KINGDOMS_UNIT_ALIVE | 1;
    Motion motion{};
    motion.stamp = 0;
    std::vector<KingdomsUnit> units(2);
    units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[0].motion = 1;
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[1].motion = 1;
    std::vector<Motion> stored(2);
    std::vector<Motion*> view{&stored[0], &stored[1]};
    ClassMotionHooks hooks{};
    hooks.sample_passability = on_sample;
    game->sim_tick = 10;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 1, hooks
    );
    OA_CHECK(move_class.near_tick == 0);
    OA_CHECK(move_class.noted_unit == 5u);
    game->sim_tick = 11;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 1, hooks
    );
    OA_CHECK(move_class.near_tick == 1);
    game->sim_tick = 150;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 1, hooks
    );
    OA_CHECK(move_class.far_tick == 0);
    game->sim_tick = 151;
    reset_counts();
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 1, hooks
    );
    OA_CHECK(move_class.far_tick == 1);
    OA_CHECK(g_samples == 2);

    reset_counts();
    move_class.near_tick = 0;
    motion.stamp = 5;
    game->sim_tick = 0;
    oa::kingdoms::sim::movement::sim_advance_class_windows(
        move_class, grid, cursor, motion, units, view, *game, 0, hooks
    );
    OA_CHECK(g_samples == 0);

    std::array<MovementClass, 32> classes{};
    classes[31].name = 1;
    classes[31].near_tick = 5;
    KingdomsUnit stamped{};
    stamped.motion = 1;
    stamped.flags = 1;
    stamped.slot_index = 0;
    Motion stamp{};
    stamp.stamp = 0;
    game->sim_tick = 9;
    reset_counts();
    oa::kingdoms::sim::movement::sim_stamp_unit_on_class_grids(
        classes, stamped, &stamp, *game, hooks
    );
    OA_CHECK(stamp.stamp == 9);
    OA_CHECK(g_samples == 1);
    classes[31].noted_unit = 1;
    reset_counts();
    oa::kingdoms::sim::movement::sim_stamp_unit_on_class_grids(
        classes, stamped, &stamp, *game, hooks
    );
    OA_CHECK(g_samples == 0);

    move_class.noted_unit = 8;
    move_class.near_tick = 4;
    move_class.far_tick = 1;
    oa::kingdoms::sim::movement::sim_restamp_stale_unit(move_class, grid, nullptr, nullptr);
    OA_CHECK(move_class.noted_unit == 0);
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

#ifndef _WIN32
Motion g_motion{};
KingdomsUnit g_unit{};
KingdomsUnitDef g_def{};

void call_unset_send() {
    ClassMotionHooks hooks{};
    KingdomsGame game{};
    oa::kingdoms::sim::movement::sim_set_motion_mode(
        g_motion, g_unit, game, links_of(&g_def, nullptr, nullptr), 1, hooks
    );
}

void call_missing_seat() {
    NavigatorOffer offer{};
    const UnitWindow window{};
    oa::kingdoms::sim::movement::sim_init_motion(
        g_motion, g_unit, links_of(&g_def, nullptr, nullptr), offer, window
    );
}

void call_short_grid() {
    std::vector<uint32_t> words(2);
    ClassGrid grid{words};
    MovementClass move_class{};
    ClassMotionHooks hooks{};
    oa::kingdoms::sim::movement::sim_alloc_class_grid(move_class, 3, 8, grid, hooks);
}

void call_missing_motion() {
    g_unit.motion = 1;
    g_def.max_velocity = 1000;
    g_motion.along = 1;
    (void)oa::kingdoms::sim::movement::sim_speed_percent(
        g_motion, g_unit, links_of(&g_def, nullptr, nullptr)
    );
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

} // namespace

int main() {
    check_damp();
    check_mode();
    check_percents();
    check_move_rate();
    check_init_motion();
    check_step_and_flyer();
    check_carried_and_ground();
    check_classes();
    check_windows();
    check_bad_depth_copy();
#ifndef _WIN32
    g_motion = {};
    g_unit = {};
    g_def = {};
    expect_program_end("not implemented: send_activity\n", call_unset_send);
    expect_program_end("missing record: seat\n", call_missing_seat);
    expect_program_end("missing record: class_grid\n", call_short_grid);
    expect_program_end("missing record: motion\n", call_missing_motion);
#endif
    return oa::test::check_exit_status();
}
