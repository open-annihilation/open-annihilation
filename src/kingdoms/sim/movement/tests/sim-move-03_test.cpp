// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path-node heap, flight start, pitched speed and steering.
// Expected values are literals.

#include "oa/kingdoms/sim/movement/ground.hpp"

#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <span>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::movement::ClassMotionHooks;
using oa::kingdoms::sim::movement::GroundHooks;
using oa::kingdoms::sim::movement::GroundMotion;
using oa::kingdoms::sim::movement::Motion;
using oa::kingdoms::sim::movement::UnitLinks;
using oa::kingdoms::sim::movement::PathNode;
using oa::kingdoms::sim::movement::PathNodeHeap;
using oa::kingdoms::sim::movement::RouteSpan;
using oa::kingdoms::sim::movement::path_grow_node_heap;
using oa::kingdoms::sim::movement::path_sift_heap_down;
using oa::kingdoms::sim::movement::sim_begin_flight;
using oa::kingdoms::sim::movement::sim_limit_speed_by_pitch;
using oa::kingdoms::sim::movement::sim_steer_toward_goal;
using oa::kingdoms::sim::script::calls::ScriptCallHooks;
using oa::kingdoms::sim::script::calls::heading_changed_bit;

struct Seen {
    const char* names[16]{};
    int count = 0;
    int32_t scaled_value = 9000;
    int32_t terrain_on = 0;
    int32_t present = 1;
    int32_t ground = 0;
    int32_t water = 0;
    int32_t factor = 0;
    int32_t goal = 0;
    int32_t squad = -1;
    int32_t clear_slots = 0;
    int32_t carry_parent = 1;
    int32_t carry_piece = 0;
    int32_t carry_mode = 0;
    int32_t carry_flag = 0;
    int32_t activity_kind = 0;
    int32_t activity_value = 0;
    uint32_t play_script = 0;
    int32_t play_arg0 = -1;
    int32_t play_arg1 = -1;
    int32_t sent_kind = -1;
    int32_t sent_active = -1;
    const char* play_name = nullptr;
    const char* post_name = nullptr;
    uint32_t on_navigator = 0;
    uint32_t factor_navigator = 0;
    uint32_t goal_navigator = 0;
    int route_index[4]{};
    int routes = 0;
    int scaled_calls = 0;
    int ground_calls = 0;
    int water_calls = 0;
    RouteSpan spans[2]{};
};

void note(Seen* seen, const char* name) {
    if (seen->count < 16)
        seen->names[seen->count] = name;
    ++seen->count;
}

void clear_busy(void* context, KingdomsUnit*, int32_t slots) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "clear_weapon_busy");
    seen->clear_slots = slots;
}

void carry(
    void* context, KingdomsUnit*, int32_t parent, int32_t piece, int32_t mode, int32_t flag
) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "send_carry_link");
    seen->carry_parent = parent;
    seen->carry_piece = piece;
    seen->carry_mode = mode;
    seen->carry_flag = flag;
}

void activity(void* context, KingdomsUnit*, int32_t kind, int32_t value) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "toggle_activity");
    seen->activity_kind = kind;
    seen->activity_value = value;
}

void play(void* context, uint32_t script, const char* name, int32_t arg0, int32_t arg1) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "play_and_post");
    seen->play_script = script;
    seen->play_name = name;
    seen->play_arg0 = arg0;
    seen->play_arg1 = arg1;
}

void post(void* context, KingdomsUnit*, const char* name) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "post_script_event");
    seen->post_name = name;
}

void send_activity(void* context, KingdomsUnit&, int32_t kind, int32_t active) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "send_activity");
    seen->sent_kind = kind;
    seen->sent_active = active;
}

int32_t terrain_on(void* context, uint32_t navigator) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "terrain_enabled");
    seen->on_navigator = navigator;
    return seen->terrain_on;
}

int32_t terrain_present(void* context, KingdomsPlayer*, int32_t squad) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "terrain_present");
    seen->squad = squad;
    return seen->present;
}

int32_t terrain_ground(void* context, KingdomsPlayer*, int32_t squad) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "terrain_ground");
    seen->squad = squad;
    ++seen->ground_calls;
    return seen->ground;
}

int32_t terrain_water(void* context, KingdomsPlayer*, int32_t squad) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "terrain_water");
    seen->squad = squad;
    ++seen->water_calls;
    return seen->water;
}

int32_t* terrain_factor(void* context, uint32_t navigator, int32_t* out) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "terrain_factor");
    seen->factor_navigator = navigator;
    *out = seen->factor;
    return out;
}

int32_t goal_present(void* context, uint32_t navigator) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "goal_present");
    seen->goal_navigator = navigator;
    return seen->goal;
}

void read_route(void* context, uint32_t navigator, RouteSpan* out, int32_t index) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "read_route");
    (void)navigator;
    if (seen->routes < 4)
        seen->route_index[seen->routes] = index;
    const int slot = index == 3 ? 1 : 0;
    *out = seen->spans[slot];
    ++seen->routes;
}

int32_t* scaled_limit(void* context, KingdomsUnit*, int32_t* out) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "scaled_speed_limit");
    ++seen->scaled_calls;
    *out = seen->scaled_value;
    return out;
}

GroundHooks all_hooks(Seen& seen) {
    GroundHooks hooks{};
    hooks.context = &seen;
    hooks.clear_weapon_busy = clear_busy;
    hooks.send_carry_link = carry;
    hooks.toggle_activity = activity;
    hooks.play_and_post = play;
    hooks.post_script_event = post;
    hooks.terrain_enabled = terrain_on;
    hooks.terrain_present = terrain_present;
    hooks.terrain_ground = terrain_ground;
    hooks.terrain_water = terrain_water;
    hooks.terrain_factor = terrain_factor;
    hooks.goal_present = goal_present;
    hooks.read_route = read_route;
    hooks.scaled_speed_limit = scaled_limit;
    return hooks;
}

void expect_name(const Seen& seen, int index, const char* name) {
    OA_CHECK(index < seen.count);
    if (index < seen.count)
        OA_CHECK(std::strcmp(seen.names[index], name) == 0);
}

void check_sift(const int32_t* keys, int count, const int* order_of, const int* slots) {
    PathNode nodes[8]{};
    PathNode* order[8]{};
    for (int i = 0; i < count; ++i) {
        nodes[i].key = keys[i];
        nodes[i].heap_slot = 99;
        order[i] = &nodes[i];
    }
    PathNodeHeap heap{};
    heap.nodes = nodes;
    heap.order = order;
    heap.node_count = count;
    heap.heap_count = count;
    path_sift_heap_down(heap, 0);
    for (int i = 0; i < count; ++i) {
        OA_CHECK(order[i] == &nodes[order_of[i]]);
        OA_CHECK(nodes[i].heap_slot == slots[i]);
    }
}

void check_sift_cases() {
    const int32_t a[] = {5, 1, 4};
    const int ao[] = {1, 0, 2};
    const int as[] = {1, 0, 99};
    check_sift(a, 3, ao, as);

    const int32_t b[] = {5, 4, 1};
    const int bo[] = {2, 1, 0};
    const int bs[] = {2, 99, 0};
    check_sift(b, 3, bo, bs);

    const int32_t c[] = {2, 2, 2};
    const int co[] = {0, 1, 2};
    const int cs[] = {0, 99, 99};
    check_sift(c, 3, co, cs);

    const int32_t d[] = {1, 0, 2};
    const int dorder[] = {1, 0, 2};
    const int ds[] = {1, 0, 99};
    check_sift(d, 3, dorder, ds);

    const int32_t e[] = {9, 8, 7, 3, 6, 5, 1};
    const int eo[] = {2, 1, 6, 3, 4, 5, 0};
    const int es[] = {6, 99, 0, 99, 99, 99, 2};
    check_sift(e, 7, eo, es);

    const int32_t f[] = {5, 2, 2};
    const int fo[] = {1, 0, 2};
    const int fs[] = {1, 0, 99};
    check_sift(f, 3, fo, fs);

    const int32_t g[] = {5, 1};
    const int go[] = {1, 0};
    const int gs[] = {1, 0};
    check_sift(g, 2, go, gs);
}

void grow_to(
    PathNodeHeap& heap, std::span<PathNode> nodes, std::span<PathNode*> order, int32_t requested
) {
    heap.nodes = nodes.data();
    heap.order = order.data();
    path_grow_node_heap(heap, nodes, order, requested);
}

void check_grow_cases() {
    PathNode nodes[80]{};
    PathNode* order[80]{};
    nodes[0].payload_a = 123;
    order[0] = &nodes[1];
    PathNodeHeap heap{};
    heap.free_head = 7;
    heap.node_count = 1;
    heap.heap_count = 1;
    heap.capacity = 16;
    grow_to(heap, nodes, order, -1);
    OA_CHECK(heap.capacity == 40);
    OA_CHECK(heap.free_head == 7);
    OA_CHECK(heap.node_count == 1);
    OA_CHECK(heap.heap_count == 1);
    OA_CHECK(heap.nodes == nodes);
    OA_CHECK(order[0] == &nodes[1]);
    OA_CHECK(nodes[0].payload_a == 123);

    heap.capacity = 16;
    grow_to(heap, nodes, order, 16);
    OA_CHECK(heap.capacity == 16);

    heap.capacity = 16;
    grow_to(heap, nodes, order, 50);
    OA_CHECK(heap.capacity == 50);

    heap.capacity = 40;
    order[0] = &nodes[1];
    grow_to(heap, nodes, order, -1);
    OA_CHECK(heap.capacity == 76);
    OA_CHECK(order[0] == &nodes[1]);
}

void check_grow_accepts_last_index() {
    static PathNode nodes[65536];
    static PathNode* order[65536];
    PathNodeHeap heap{};
    heap.free_head = 4;
    heap.node_count = 0;
    heap.heap_count = 0;
    heap.capacity = 1;
    grow_to(heap, std::span<PathNode>(nodes, 65536), std::span<PathNode*>(order, 65536), 65536);
    OA_CHECK(heap.capacity == 65536);
    OA_CHECK(heap.free_head == 4);
    OA_CHECK(heap.node_count == 0);
    OA_CHECK(heap.heap_count == 0);
}

struct Bench {
    GroundMotion motion{};
    GroundMotion other{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    KingdomsPlayer seat{};
    Seen seen{};
    uint32_t navigator_a = 1;
    uint32_t navigator_b = 2;
    ScriptCallHooks scripts{};
};

void limit(Bench& bench, GroundMotion* unit_motion, int32_t delta, int32_t class_index = 0) {
    sim_limit_speed_by_pitch(
        bench.motion,
        bench.unit,
        unit_motion,
        bench.def,
        &bench.seat,
        delta,
        class_index,
        all_hooks(bench.seen)
    );
}

void expect_velocity(const GroundMotion& motion, int32_t speed, int32_t x, int32_t y, int32_t z) {
    OA_CHECK(motion.speed == speed);
    OA_CHECK(motion.along == x);
    OA_CHECK(motion.cross == y);
    OA_CHECK(motion.lateral == z);
}

void check_speed_cases() {
    Bench bench;
    bench.unit.speed_limit = 5000;
    limit(bench, &bench.motion, 1000);
    expect_velocity(bench.motion, 1000, 0, 0, -1000);

    Bench slow;
    slow.motion.speed = 100;
    slow.unit.speed_limit = 5000;
    limit(slow, &slow.motion, -500);
    expect_velocity(slow.motion, 0, 0, 0, 0);

    Bench up;
    up.unit.speed_limit = 100000;
    up.def.max_velocity = 200000;
    up.unit.pitch = 10240;
    limit(up, &up.motion, 100000);
    expect_velocity(up.motion, 14999, 0, 0, -14999);

    Bench down;
    down.unit.speed_limit = 100000;
    down.def.max_velocity = 200000;
    down.unit.pitch = static_cast<uint16_t>(static_cast<int16_t>(-10240));
    limit(down, &down.motion, 100000);
    expect_velocity(down.motion, 25000, 0, 0, -25000);

    Bench flat;
    flat.unit.speed_limit = 0x10000;
    flat.unit.heading = 16384;
    limit(flat, &flat.motion, 100000);
    expect_velocity(flat.motion, 65536, -65536, 0, 0);

    Bench fast;
    fast.motion.flags = 0x100;
    fast.unit.speed_limit = 0x10000;
    limit(fast, &fast.motion, 100000);
    expect_velocity(fast.motion, 43712, 0, 0, -43712);

    Bench crawl;
    crawl.motion.flags = 0x200;
    crawl.unit.speed_limit = 0x10000;
    limit(crawl, &crawl.motion, 100000);
    expect_velocity(crawl.motion, 21823, 0, 0, -21823);

    Bench road;
    road.other.flags = 0x800;
    road.def.road_multiplier = 0x20000;
    road.unit.speed_limit = 0x10000;
    road.def.max_velocity = 0x40000;
    limit(road, &road.other, 200000);
    expect_velocity(road.motion, 131072, 0, 0, -131072);

    Bench water;
    water.motion.flags = 0x200;
    water.other.flags = 0x1000;
    water.def.water_multiplier = 0x8000;
    water.unit.speed_limit = 0x10000;
    water.def.max_velocity = 0x40000;
    limit(water, &water.other, 200000);
    expect_velocity(water.motion, 10911, 0, 0, -10911);

    Bench ground;
    ground.motion.navigator = ground.navigator_a;
    ground.motion.cross = 0x1234;
    ground.seen.terrain_on = 1;
    ground.seen.present = 1;
    ground.seen.ground = 0x8000;
    ground.seat.occupied = 1;
    ground.seat.status = 1;
    ground.unit.speed_limit = 0x40000;
    ground.def.max_velocity = 0x80000;
    limit(ground, &ground.motion, 100000, 7);
    expect_velocity(ground.motion, 65536, 0, 0, -65536);
    OA_CHECK(ground.seen.ground_calls == 1);
    OA_CHECK(ground.seen.water_calls == 0);
    OA_CHECK(ground.seen.squad == 7);
    OA_CHECK(ground.seen.on_navigator == ground.navigator_a);

    Bench floater;
    floater.motion.navigator = floater.navigator_a;
    floater.seen.terrain_on = 1;
    floater.seen.present = 1;
    floater.seen.water = 0x20000;
    floater.seat.occupied = 1;
    floater.seat.status = 2;
    floater.unit.speed_limit = 0x40000;
    floater.def.trait_flags = OA_KINGDOMS_TRAIT_FLOATER;
    floater.def.min_water_depth = 1;
    floater.def.max_velocity = 0x80000;
    limit(floater, &floater.motion, 100000, 9);
    expect_velocity(floater.motion, 65536, 0, 0, -65536);
    OA_CHECK(floater.seen.water_calls == 1);
    OA_CHECK(floater.seen.ground_calls == 0);
    OA_CHECK(floater.seen.squad == 9);

    Bench absent;
    absent.motion.navigator = absent.navigator_a;
    absent.seen.terrain_on = 1;
    absent.seen.present = 0;
    absent.seat.occupied = 1;
    absent.seat.status = 1;
    absent.unit.speed_limit = 50000;
    limit(absent, &absent.motion, 100000);
    expect_velocity(absent.motion, 50000, 0, 0, -50000);
    OA_CHECK(absent.seen.ground_calls == 0);

    Bench factor;
    factor.motion.navigator = factor.navigator_a;
    factor.other.navigator = factor.navigator_b;
    factor.seen.terrain_on = 1;
    factor.seen.factor = 200000;
    factor.seat.occupied = 0;
    factor.unit.speed_limit = 0x40000;
    factor.def.max_velocity = 0x80000;
    limit(factor, &factor.other, 100000);
    expect_velocity(factor.motion, 100000, 0, 0, -100000);
    OA_CHECK(factor.seen.on_navigator == factor.navigator_a);
    OA_CHECK(factor.seen.factor_navigator == factor.navigator_b);

    Bench kept;
    kept.motion.flags = 0x100;
    kept.motion.navigator = kept.navigator_a;
    kept.seen.terrain_on = 1;
    kept.seen.present = 1;
    kept.seen.ground = 0x8000;
    kept.seat.occupied = 1;
    kept.seat.status = 1;
    kept.unit.speed_limit = 0x40000;
    kept.def.max_velocity = 0x80000;
    limit(kept, &kept.motion, 100000);
    expect_velocity(kept.motion, 65536, 0, 0, -65536);
}

ClassMotionHooks class_hooks_for(Seen& seen) {
    ClassMotionHooks hooks{};
    hooks.context = &seen;
    hooks.send_activity = send_activity;
    return hooks;
}

void check_flight_cases() {
    Bench full;
    Motion motion{};
    motion.flags = 1;
    full.unit.carrier = 0x55;
    full.unit.script = 0xABC0;
    const GroundHooks hooks = all_hooks(full.seen);
    const KingdomsGame game{};
    const UnitLinks links{};
    sim_begin_flight(full.unit, 11, 22, 0, &motion, game, links, class_hooks_for(full.seen), hooks);
    OA_CHECK(full.seen.count == 6);
    expect_name(full.seen, 0, "clear_weapon_busy");
    expect_name(full.seen, 1, "send_carry_link");
    expect_name(full.seen, 2, "toggle_activity");
    expect_name(full.seen, 3, "play_and_post");
    expect_name(full.seen, 4, "post_script_event");
    expect_name(full.seen, 5, "send_activity");
    OA_CHECK(full.seen.clear_slots == 3);
    OA_CHECK(full.seen.carry_parent == 0);
    OA_CHECK(full.seen.carry_piece == -1);
    OA_CHECK(full.seen.carry_mode == 2);
    OA_CHECK(full.seen.carry_flag == 1);
    OA_CHECK(full.seen.activity_kind == 1);
    OA_CHECK(full.seen.activity_value == 1);
    OA_CHECK(full.seen.play_script == 0xABC0u);
    OA_CHECK(std::strcmp(full.seen.play_name, "BeginFlight") == 0);
    OA_CHECK(full.seen.play_arg0 == 0);
    OA_CHECK(full.seen.play_arg1 == 1);
    OA_CHECK(std::strcmp(full.seen.post_name, "BeginFlight") == 0);
    OA_CHECK(full.seen.sent_kind == 1);
    OA_CHECK(full.seen.sent_active == 1);
    OA_CHECK(motion.flags == 2);

    Bench quiet;
    Motion quiet_motion{};
    quiet_motion.flags = 0;
    sim_begin_flight(
        quiet.unit,
        11,
        22,
        1,
        &quiet_motion,
        game,
        links,
        class_hooks_for(quiet.seen),
        all_hooks(quiet.seen)
    );
    OA_CHECK(quiet.seen.count == 2);
    expect_name(quiet.seen, 0, "clear_weapon_busy");
    expect_name(quiet.seen, 1, "toggle_activity");
    OA_CHECK(quiet_motion.flags == 0);
}

void steer_goal(Bench& bench, GroundMotion* unit_motion) {
    sim_steer_toward_goal(
        bench.motion,
        bench.unit,
        unit_motion,
        bench.def,
        &bench.seat,
        0,
        all_hooks(bench.seen),
        bench.scripts
    );
}

void prepare_goal(Bench& bench) {
    bench.motion.navigator = bench.navigator_a;
    bench.seen.goal = 1;
    bench.seen.terrain_on = 0;
    bench.seen.scaled_value = 9000;
    bench.def.brake_rate = 1000;
    bench.def.acceleration = 5000;
    bench.def.turn_rate = 5000;
    bench.def.turn_in_place_rate = 5000;
    bench.def.max_velocity = 200000;
    bench.def.road_multiplier = 0x10000;
    bench.def.water_multiplier = 0x10000;
    bench.unit.speed_limit = 100000;
    bench.motion.speed = 5000;
}

void check_steer_cases() {
    Bench coast;
    coast.motion.navigator = coast.navigator_a;
    coast.seen.goal = 0;
    coast.motion.speed = 500;
    coast.def.brake_rate = 100;
    coast.unit.speed_limit = 100000;
    steer_goal(coast, &coast.motion);
    expect_velocity(coast.motion, 400, 0, 0, -400);
    OA_CHECK(coast.motion.turn == 0);
    OA_CHECK(coast.unit.heading == 0);

    Bench face;
    face.motion.navigator = face.navigator_a;
    face.seen.goal = 0;
    face.motion.speed = 50;
    face.motion.flags = 0x10;
    face.motion.rest_heading = 100;
    face.def.brake_rate = 100;
    face.def.turn_rate = 5000;
    face.def.turn_in_place_rate = 5000;
    face.unit.heading = 40;
    face.unit.speed_limit = 100000;
    steer_goal(face, &face.motion);
    expect_velocity(face.motion, 0, 0, 0, 0);
    OA_CHECK(face.motion.turn == 60);
    OA_CHECK(face.unit.heading == 100);
    OA_CHECK((face.unit.flags & heading_changed_bit) == heading_changed_bit);

    Bench stand;
    stand.motion.navigator = stand.navigator_a;
    stand.seen.goal = 0;
    stand.motion.speed = 50;
    stand.motion.flags = 0x10;
    stand.motion.rest_heading = 100;
    stand.def.brake_rate = 100;
    stand.def.turn_rate = 5000;
    stand.def.turn_in_place_rate = 30;
    stand.unit.heading = 40;
    stand.unit.speed_limit = 100000;
    steer_goal(stand, &stand.motion);
    OA_CHECK(stand.motion.speed == 0);
    OA_CHECK(stand.motion.turn == 30);
    OA_CHECK(stand.unit.heading == 70);

    Bench road_brake;
    road_brake.motion.navigator = road_brake.navigator_a;
    road_brake.seen.goal = 0;
    road_brake.other.flags = 0x800;
    road_brake.def.road_multiplier = 0x20000;
    road_brake.motion.speed = 500;
    road_brake.def.brake_rate = 100;
    road_brake.unit.speed_limit = 100000;
    steer_goal(road_brake, &road_brake.other);
    OA_CHECK(road_brake.motion.speed == 300);

    Bench brake;
    prepare_goal(brake);
    brake.seen.spans[0].to.z = -1000;
    brake.seen.spans[1].from.z = -800;
    brake.seen.spans[1].to.z = -1200;
    steer_goal(brake, &brake.motion);
    expect_velocity(brake.motion, 4000, 0, 0, -4000);
    OA_CHECK(brake.seen.scaled_calls == 4);
    OA_CHECK(brake.seen.route_index[0] == 2);
    OA_CHECK(brake.seen.route_index[1] == 3);

    Bench accel;
    prepare_goal(accel);
    accel.seen.spans[0].to.z = -100000;
    accel.seen.spans[1].to.z = -120000;
    steer_goal(accel, &accel.motion);
    expect_velocity(accel.motion, 8000, 0, 0, -8000);
    OA_CHECK(accel.seen.scaled_calls == 4);

    Bench near;
    prepare_goal(near);
    near.seen.spans[0].to.z = -100000;
    near.seen.spans[1].from.z = -10;
    near.seen.spans[1].to.z = -5242880;
    steer_goal(near, &near.motion);
    expect_velocity(near.motion, 8000, 0, 0, -8000);
    OA_CHECK(near.seen.scaled_calls == 4);
    OA_CHECK(near.seen.count == 8);

    Bench far;
    prepare_goal(far);
    far.seen.spans[0].to.z = -100000;
    far.seen.spans[1].from.z = -10;
    far.seen.spans[1].to.z = -5242881;
    steer_goal(far, &far.motion);
    expect_velocity(far.motion, 10000, 0, 0, -10000);
    OA_CHECK(far.seen.scaled_calls == 2);
    OA_CHECK(far.seen.count == 6);

    Bench pull5;
    prepare_goal(pull5);
    pull5.motion.started_degrees = -100;
    pull5.seen.spans[0].from.x = 1000000;
    pull5.seen.spans[0].to.x = 1000000;
    pull5.seen.spans[0].to.z = -6000000;
    pull5.seen.spans[1].from.z = -10;
    pull5.seen.spans[1].to.z = -100;
    steer_goal(pull5, &pull5.motion);
    OA_CHECK(pull5.motion.turn == -1997);
    OA_CHECK(pull5.unit.heading == 63539);
    expect_velocity(pull5.motion, 4000, 780, 0, -3923);
    OA_CHECK(pull5.motion.started_degrees == -100);
    OA_CHECK(pull5.seen.scaled_calls == 4);

    Bench pull1;
    prepare_goal(pull1);
    pull1.motion.flags = 0x20;
    pull1.motion.started_degrees = -100;
    pull1.seen.spans[0].from.x = 1000000;
    pull1.seen.spans[0].to.x = 1000000;
    pull1.seen.spans[0].to.z = -6000000;
    pull1.seen.spans[1].from.z = -10;
    pull1.seen.spans[1].to.z = -100;
    steer_goal(pull1, &pull1.motion);
    OA_CHECK(pull1.motion.turn == -5000);
    OA_CHECK(pull1.unit.heading == 60536);
    expect_velocity(pull1.motion, 4000, 1842, 0, -3551);
    OA_CHECK(pull1.seen.scaled_calls == 4);
}

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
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
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_grow_past_limit() {
    static PathNode nodes[65537];
    static PathNode* order[65537];
    PathNodeHeap heap{};
    heap.nodes = nodes;
    heap.order = order;
    heap.capacity = 1;
    path_grow_node_heap(
        heap, std::span<PathNode>(nodes, 65537), std::span<PathNode*>(order, 65537), 65537
    );
}

void call_null_motion() {
    GroundMotion motion{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    Seen seen{};
    unit.speed_limit = 1000;
    sim_limit_speed_by_pitch(motion, unit, nullptr, def, nullptr, 1, 0, all_hooks(seen));
}

void call_null_navigator() {
    Bench bench;
    prepare_goal(bench);
    bench.motion.navigator = 0;
    steer_goal(bench, &bench.motion);
}

void call_null_seat() {
    Bench bench;
    bench.motion.navigator = bench.navigator_a;
    bench.seen.terrain_on = 1;
    sim_limit_speed_by_pitch(
        bench.motion, bench.unit, &bench.motion, bench.def, nullptr, 1, 0, all_hooks(bench.seen)
    );
}

void call_unset_goal() {
    Bench bench;
    prepare_goal(bench);
    GroundHooks hooks = all_hooks(bench.seen);
    hooks.goal_present = nullptr;
    sim_steer_toward_goal(
        bench.motion, bench.unit, &bench.motion, bench.def, &bench.seat, 0, hooks, bench.scripts
    );
}

void call_unset_scaled() {
    Bench bench;
    prepare_goal(bench);
    bench.seen.spans[0].to.z = -1000;
    bench.seen.spans[1].to.z = -1200;
    GroundHooks hooks = all_hooks(bench.seen);
    hooks.scaled_speed_limit = nullptr;
    sim_steer_toward_goal(
        bench.motion, bench.unit, &bench.motion, bench.def, &bench.seat, 0, hooks, bench.scripts
    );
}

void call_unset_clear() {
    KingdomsUnit unit{};
    Motion motion{};
    const KingdomsGame game{};
    const UnitLinks links{};
    Seen seen{};
    GroundHooks hooks = all_hooks(seen);
    hooks.clear_weapon_busy = nullptr;
    sim_begin_flight(unit, 0, 0, 1, &motion, game, links, class_hooks_for(seen), hooks);
}

void call_unset_send() {
    KingdomsUnit unit{};
    Motion motion{};
    motion.flags = 1;
    const KingdomsGame game{};
    const UnitLinks links{};
    ClassMotionHooks class_hooks{};
    Seen seen{};
    sim_begin_flight(unit, 0, 0, 1, &motion, game, links, class_hooks, all_hooks(seen));
}

void call_flight_null() {
    KingdomsUnit unit{};
    const KingdomsGame game{};
    const UnitLinks links{};
    ClassMotionHooks class_hooks{};
    Seen seen{};
    sim_begin_flight(unit, 0, 0, 1, nullptr, game, links, class_hooks, all_hooks(seen));
}

void check_ends() {
    expect_program_end("list full: path_nodes\n", call_grow_past_limit);
    expect_program_end("not implemented: unit.motion\n", call_null_motion);
    expect_program_end("not implemented: motion.navigator\n", call_null_navigator);
    expect_program_end("not implemented: unit.seat\n", call_null_seat);
    expect_program_end("not implemented: goal_present\n", call_unset_goal);
    expect_program_end("not implemented: scaled_speed_limit\n", call_unset_scaled);
    expect_program_end("not implemented: clear_weapon_busy\n", call_unset_clear);
    expect_program_end("not implemented: send_activity\n", call_unset_send);
    expect_program_end("not implemented: unit.motion\n", call_flight_null);
}
#endif

} // namespace

int main() {
    check_sift_cases();
    check_grow_cases();
    check_grow_accepts_last_index();
    check_speed_cases();
    check_flight_cases();
    check_steer_cases();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
