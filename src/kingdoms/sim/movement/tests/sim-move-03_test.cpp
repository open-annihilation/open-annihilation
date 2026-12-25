// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Flight start, pitched speed and steering.
// Expected values are literals.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <cstring>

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
using oa::kingdoms::sim::movement::CarryLinks;
using oa::kingdoms::sim::movement::ClassMotionHooks;
using oa::kingdoms::sim::movement::GroundHooks;
using oa::kingdoms::sim::movement::LiveNavigator;
using oa::kingdoms::sim::movement::Motion;
using oa::kingdoms::sim::movement::RouteSpan;
using oa::kingdoms::sim::movement::UnitLinks;
using oa::kingdoms::sim::movement::WorldPoint;
using oa::kingdoms::sim::movement::not_implemented_routines;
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
    const LiveNavigator* on_navigator = nullptr;
    const LiveNavigator* factor_navigator = nullptr;
    const LiveNavigator* goal_navigator = nullptr;
    int route_index[4]{};
    int routes = 0;
    int scaled_calls = 0;
    int ground_calls = 0;
    int water_calls = 0;
    int factor_calls = 0;
    char script_name[32]{};
    int32_t script_degrees = 0;
    int script_starts = 0;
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
    const CarryLinks& links,
    KingdomsUnit&,
    KingdomsUnit* parent,
    int32_t piece,
    int32_t mode,
    int32_t flag
) {
    auto* seen = static_cast<Seen*>(links.context);
    note(seen, "send_carry_link");
    seen->carry_parent = parent ? 1 : 0;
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

int32_t terrain_on(void* context, const LiveNavigator& navigator) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "terrain_enabled");
    seen->on_navigator = &navigator;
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

int32_t* terrain_factor(void* context, const LiveNavigator& navigator, int32_t* out) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "terrain_factor");
    seen->factor_navigator = &navigator;
    ++seen->factor_calls;
    *out = seen->factor;
    return out;
}

int32_t goal_present(void* context, const LiveNavigator& navigator) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "goal_present");
    seen->goal_navigator = &navigator;
    return seen->goal;
}

void read_route(void* context, const LiveNavigator& navigator, RouteSpan* out, int32_t index) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "read_route");
    (void)navigator;
    if (seen->routes < 4)
        seen->route_index[seen->routes] = index;
    const int slot = index == 3 ? 1 : 0;
    *out = seen->spans[slot];
    if (index == 3)
        out->after = seen->spans[0].to;
    ++seen->routes;
}

int32_t* scaled_limit(void* context, KingdomsUnit*, int32_t* out) {
    auto* seen = static_cast<Seen*>(context);
    note(seen, "scaled_speed_limit");
    ++seen->scaled_calls;
    *out = seen->scaled_value;
    return out;
}

int32_t start_script(
    void* context,
    uint32_t,
    const char* name,
    uint32_t,
    int32_t,
    int32_t,
    int32_t degrees,
    int32_t,
    int32_t,
    int32_t
) {
    auto* seen = static_cast<Seen*>(context);
    std::snprintf(seen->script_name, sizeof seen->script_name, "%s", name ? name : "");
    seen->script_degrees = degrees;
    ++seen->script_starts;
    return 1;
}

GroundHooks all_hooks(Seen& seen) {
    GroundHooks hooks{};
    hooks.context = &seen;
    hooks.clear_weapon_busy = clear_busy;
    hooks.carry.context = &seen;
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

struct Bench {
    Motion motion{};
    Motion other{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    KingdomsPlayer seat{};
    Seen seen{};
    LiveNavigator navigator{};
    LiveNavigator unit_navigator{};
    ScriptCallHooks scripts{};
};

void limit(Bench& bench, Motion* unit_motion, int32_t delta) {
    const LiveNavigator& unit_nav =
        unit_motion == &bench.motion ? bench.navigator : bench.unit_navigator;
    sim_limit_speed_by_pitch(
        bench.motion,
        bench.unit,
        unit_motion,
        bench.def,
        &bench.seat,
        delta,
        bench.navigator,
        unit_nav,
        all_hooks(bench.seen)
    );
}

void expect_velocity(const Motion& motion, int32_t speed, int32_t x, int32_t y, int32_t z) {
    OA_CHECK(motion.speed == speed);
    OA_CHECK(motion.along == x);
    OA_CHECK(motion.cross == y);
    OA_CHECK(motion.lateral == z);
}

void prepare_base(Bench& bench) {
    bench.motion.navigator = 1;
    bench.seen.terrain_on = 1;
    bench.unit.speed_limit = 0x40000;
    bench.def.max_velocity = 0x80000;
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
    ground.motion.navigator = 1;
    ground.motion.cross = 0x1234;
    ground.seen.terrain_on = 1;
    ground.seen.present = 1;
    ground.seen.ground = 0x8000;
    ground.seat.occupied = 1;
    ground.seat.status = 1;
    ground.unit.squad_index = 7;
    ground.unit.speed_limit = 0x40000;
    ground.def.max_velocity = 0x80000;
    limit(ground, &ground.motion, 100000);
    expect_velocity(ground.motion, 65536, 0, 0, -65536);
    OA_CHECK(ground.seen.ground_calls == 1);
    OA_CHECK(ground.seen.water_calls == 0);
    OA_CHECK(ground.seen.squad == 7);
    OA_CHECK(ground.seen.on_navigator == &ground.navigator);

    Bench floater;
    floater.motion.navigator = 1;
    floater.seen.terrain_on = 1;
    floater.seen.present = 1;
    floater.seen.water = 0x20000;
    floater.seat.occupied = 1;
    floater.seat.status = 2;
    floater.unit.squad_index = 9;
    floater.unit.speed_limit = 0x40000;
    floater.def.trait_flags = OA_KINGDOMS_TRAIT_FLOATER;
    floater.def.min_water_depth = 1;
    floater.def.max_velocity = 0x80000;
    limit(floater, &floater.motion, 100000);
    expect_velocity(floater.motion, 65536, 0, 0, -65536);
    OA_CHECK(floater.seen.water_calls == 1);
    OA_CHECK(floater.seen.ground_calls == 0);
    OA_CHECK(floater.seen.squad == 9);

    Bench absent;
    absent.motion.navigator = 1;
    absent.seen.terrain_on = 1;
    absent.seen.present = 0;
    absent.seat.occupied = 1;
    absent.seat.status = 1;
    absent.unit.speed_limit = 50000;
    limit(absent, &absent.motion, 100000);
    expect_velocity(absent.motion, 50000, 0, 0, -50000);
    OA_CHECK(absent.seen.ground_calls == 0);

    Bench factor;
    factor.motion.navigator = 1;
    factor.other.navigator = 2;
    factor.seen.terrain_on = 1;
    factor.seen.factor = 200000;
    factor.seat.occupied = 0;
    factor.unit.speed_limit = 0x40000;
    factor.def.max_velocity = 0x80000;
    limit(factor, &factor.other, 100000);
    expect_velocity(factor.motion, 100000, 0, 0, -100000);
    OA_CHECK(factor.seen.on_navigator == &factor.navigator);
    OA_CHECK(factor.seen.factor_navigator == &factor.unit_navigator);

    Bench kept;
    kept.motion.flags = 0x100;
    kept.motion.navigator = 1;
    kept.seen.terrain_on = 1;
    kept.seen.present = 1;
    kept.seen.ground = 0x8000;
    kept.seat.occupied = 1;
    kept.seat.status = 1;
    kept.unit.speed_limit = 0x40000;
    kept.def.max_velocity = 0x80000;
    limit(kept, &kept.motion, 100000);
    expect_velocity(kept.motion, 65536, 0, 0, -65536);

    Bench empty_seat;
    prepare_base(empty_seat);
    empty_seat.seat.occupied = 0;
    empty_seat.seat.status = 1;
    empty_seat.seen.factor = 0x30000;
    limit(empty_seat, &empty_seat.motion, 100000);
    expect_velocity(empty_seat.motion, 98304, 0, 0, -98304);
    OA_CHECK(empty_seat.seen.factor_calls == 1);
    OA_CHECK(empty_seat.seen.ground_calls == 0);
    OA_CHECK(empty_seat.seen.water_calls == 0);
    expect_name(empty_seat.seen, 0, "terrain_enabled");
    expect_name(empty_seat.seen, 1, "terrain_factor");

    Bench mode_ground;
    prepare_base(mode_ground);
    mode_ground.motion.flags = 0x100;
    mode_ground.seat.occupied = 1;
    mode_ground.seat.status = 1;
    mode_ground.seen.present = 1;
    mode_ground.seen.ground = 0x60000;
    limit(mode_ground, &mode_ground.motion, 0x100000);
    expect_velocity(mode_ground.motion, 174848, 0, 0, -174848);

    Bench dry_floater;
    prepare_base(dry_floater);
    dry_floater.seat.occupied = 1;
    dry_floater.seat.status = 1;
    dry_floater.seen.present = 1;
    dry_floater.def.trait_flags = OA_KINGDOMS_TRAIT_FLOATER;
    dry_floater.def.min_water_depth = 0;
    dry_floater.seen.ground = 0x8000;
    dry_floater.seen.water = 0x30000;
    limit(dry_floater, &dry_floater.motion, 0x100000);
    OA_CHECK(dry_floater.seen.ground_calls == 1);
    OA_CHECK(dry_floater.seen.water_calls == 0);
    expect_velocity(dry_floater.motion, 65536, 0, 0, -65536);

    Bench wet_hull;
    prepare_base(wet_hull);
    wet_hull.seat.occupied = 1;
    wet_hull.seat.status = 1;
    wet_hull.seen.present = 1;
    wet_hull.def.min_water_depth = 1;
    wet_hull.seen.ground = 0x8000;
    wet_hull.seen.water = 0x30000;
    limit(wet_hull, &wet_hull.motion, 0x100000);
    OA_CHECK(wet_hull.seen.ground_calls == 1);
    OA_CHECK(wet_hull.seen.water_calls == 0);
    expect_velocity(wet_hull.motion, 65536, 0, 0, -65536);

    Bench zero_ground;
    prepare_base(zero_ground);
    zero_ground.seat.occupied = 1;
    zero_ground.seat.status = 1;
    zero_ground.seen.present = 1;
    zero_ground.seen.ground = 0;
    limit(zero_ground, &zero_ground.motion, 0x100000);
    expect_velocity(zero_ground.motion, 262144, 0, 0, -262144);

    Bench road_ground;
    prepare_base(road_ground);
    road_ground.other.flags = 0x800;
    road_ground.def.road_multiplier = 0x8000;
    road_ground.seat.occupied = 1;
    road_ground.seat.status = 1;
    road_ground.seen.present = 1;
    road_ground.seen.ground = 0x8000;
    limit(road_ground, &road_ground.other, 0x100000);
    expect_velocity(road_ground.motion, 32768, 0, 0, -32768);

    Bench own_road;
    prepare_base(own_road);
    own_road.motion.flags = 0x800;
    own_road.other.flags = 0;
    own_road.def.road_multiplier = 0x8000;
    own_road.seat.occupied = 1;
    own_road.seat.status = 1;
    own_road.seen.present = 1;
    own_road.seen.ground = 0x8000;
    limit(own_road, &own_road.other, 0x100000);
    expect_velocity(own_road.motion, 65536, 0, 0, -65536);
}

ClassMotionHooks class_hooks_for(Seen& seen) {
    ClassMotionHooks hooks{};
    hooks.context = &seen;
    hooks.send_activity = send_activity;
    return hooks;
}

// clang-format off
// Reference cases, generated: set txmmvmgmgz, 5 cases. Do not edit by hand.
enum BeginFlightBuffer : int8_t { begin_flight_unit, begin_flight_motion };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BeginFlightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BeginFlightCase {
    const char* name{};
    BeginFlightRef unit_arg{};
    int32_t kept_second{};
    int32_t kept_third{};
    int32_t suppress{};
    BeginFlightRef unit_motion{};
    uint32_t unit_carrier{};
    uint32_t unit_script{};
    uint16_t motion_flags{};
    /// Index into begin_flight_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into begin_flight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BeginFlightCase begin_flight_cases[] = {
    {"suppress other than one", {begin_flight_unit, 0}, 11, 22, 2, {begin_flight_motion, 0}, 0u, 7u, 0u, 0, 0, 0, 2},
    {"play the name", {begin_flight_unit, 0}, 0, 0, 0, {begin_flight_motion, 0}, 0u, 7u, 0u, 0, 0, 2, 4},
    {"carried and quiet", {begin_flight_unit, 0}, 1, 2, 1, {begin_flight_motion, 0}, 4u, 3u, 4u, 0, 0, 6, 3},
    {"mode bit beside other bits", {begin_flight_unit, 0}, 0, 0, 1, {begin_flight_motion, 0}, 0u, 9u, 2053u, 0, 1, 9, 3},
    {"other mode bits stay", {begin_flight_unit, 0}, 0, 0, 1, {begin_flight_motion, 0}, 0u, 9u, 2050u, 1, 0, 12, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BeginFlightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BeginFlightChange begin_flight_changes[] = {
    {begin_flight_motion, 54, 0x06},
};
enum BeginFlightCalled : uint8_t { begin_flight_calls_clear_weapon_busy, begin_flight_calls_send_carry_link, begin_flight_calls_toggle_activity, begin_flight_calls_play_and_post, begin_flight_calls_post_script_event };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BeginFlightCall {
    BeginFlightCalled called{};
    uint8_t argument_count{};
    BeginFlightRef arguments[5]{};
    BeginFlightRef result{};
};
inline constexpr BeginFlightCall begin_flight_calls[] = {
    {begin_flight_calls_clear_weapon_busy, 2, {{begin_flight_unit, 0}, {-1, 3}}, {-1, 0}},
    {begin_flight_calls_toggle_activity, 3, {{begin_flight_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {begin_flight_calls_clear_weapon_busy, 2, {{begin_flight_unit, 0}, {-1, 3}}, {-1, 0}},
    {begin_flight_calls_toggle_activity, 3, {{begin_flight_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {begin_flight_calls_play_and_post, 4, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {begin_flight_calls_post_script_event, 2, {{begin_flight_unit, 0}, {-3, 0}}, {-1, 0}},
    {begin_flight_calls_clear_weapon_busy, 2, {{begin_flight_unit, 0}, {-1, 3}}, {-1, 0}},
    {begin_flight_calls_send_carry_link, 5, {{begin_flight_unit, 0}, {-1, 0}, {-1, 4294967295}, {-1, 2}, {-1, 1}}, {-1, 0}},
    {begin_flight_calls_toggle_activity, 3, {{begin_flight_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {begin_flight_calls_clear_weapon_busy, 2, {{begin_flight_unit, 0}, {-1, 3}}, {-1, 0}},
    {begin_flight_calls_toggle_activity, 3, {{begin_flight_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {begin_flight_calls_toggle_activity, 3, {{begin_flight_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {begin_flight_calls_clear_weapon_busy, 2, {{begin_flight_unit, 0}, {-1, 3}}, {-1, 0}},
    {begin_flight_calls_toggle_activity, 3, {{begin_flight_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
};
// End of reference cases txmmvmgmgz.
// clang-format on

// clang-format off
// Reference cases, generated: set vqkqvxprmx, 6 cases. Do not edit by hand.
enum LimitSpeedBuffer : int8_t { limit_speed_motion, limit_speed_unit_motion, limit_speed_unit, limit_speed_definition, limit_speed_seat, limit_speed_navigator, limit_speed_unit_navigator, limit_speed_methods, limit_speed_answers };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LimitSpeedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LimitSpeedCase {
    const char* name{};
    LimitSpeedRef motion_arg{};
    LimitSpeedRef unit_arg{};
    int32_t delta{};
    LimitSpeedRef motion_navigator{};
    int32_t motion_speed{};
    uint16_t motion_flags{};
    LimitSpeedRef unit_motion_navigator{};
    uint16_t unit_motion_flags{};
    LimitSpeedRef unit_motion{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    LimitSpeedRef unit_definition{};
    LimitSpeedRef unit_seat{};
    uint32_t unit_squad{};
    int32_t unit_speed_limit{};
    int32_t definition_max_velocity{};
    int32_t definition_water_multiplier{};
    int32_t definition_road_multiplier{};
    int16_t definition_min_water_depth{};
    uint32_t definition_trait_flags{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    LimitSpeedRef navigator_methods{};
    LimitSpeedRef unit_navigator_methods{};
    uint32_t methods_enabled{};
    uint32_t methods_factor{};
    int32_t answers_factor{};
    /// Index into limit_speed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into limit_speed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LimitSpeedCase limit_speed_cases[] = {
    {"empty seat asks for a factor", {limit_speed_motion, 0}, {limit_speed_unit, 0}, 100000, {limit_speed_navigator, 0}, 0, 0u, {limit_speed_unit_navigator, 0}, 0u, {limit_speed_motion, 0}, 0u, 0u, {limit_speed_definition, 0}, {limit_speed_seat, 0}, 7u, 262144, 524288, 0, 0, 0, 0u, 0u, 1u, {limit_speed_methods, 0}, {limit_speed_methods, 0}, 8900624u, 15416336u, 196608, 0, 5, 0, 2},
    {"mode scale stays on the ground factor", {limit_speed_motion, 0}, {limit_speed_unit, 0}, 1048576, {limit_speed_navigator, 0}, 0, 256u, {limit_speed_unit_navigator, 0}, 256u, {limit_speed_motion, 0}, 0u, 0u, {limit_speed_definition, 0}, {limit_speed_seat, 0}, 7u, 262144, 524288, 0, 0, 0, 0u, 1u, 1u, {limit_speed_methods, 0}, {limit_speed_methods, 0}, 8900624u, 15416336u, 0, 5, 5, 2, 3},
    {"floater with no depth stays on the ground", {limit_speed_motion, 0}, {limit_speed_unit, 0}, 1048576, {limit_speed_navigator, 0}, 0, 0u, {limit_speed_unit_navigator, 0}, 0u, {limit_speed_motion, 0}, 0u, 0u, {limit_speed_definition, 0}, {limit_speed_seat, 0}, 9u, 262144, 524288, 0, 0, 0, 524288u, 1u, 1u, {limit_speed_methods, 0}, {limit_speed_methods, 0}, 8900624u, 15416336u, 0, 10, 3, 5, 3},
    {"a zero ground factor is not raised", {limit_speed_motion, 0}, {limit_speed_unit, 0}, 1048576, {limit_speed_navigator, 0}, 0, 0u, {limit_speed_unit_navigator, 0}, 0u, {limit_speed_motion, 0}, 0u, 0u, {limit_speed_definition, 0}, {limit_speed_seat, 0}, 7u, 262144, 524288, 0, 0, 0, 0u, 1u, 1u, {limit_speed_methods, 0}, {limit_speed_methods, 0}, 8900624u, 15416336u, 0, 13, 3, 8, 3},
    {"road bits on the unit motion", {limit_speed_motion, 0}, {limit_speed_unit, 0}, 1048576, {limit_speed_navigator, 0}, 0, 0u, {limit_speed_unit_navigator, 0}, 2048u, {limit_speed_unit_motion, 0}, 0u, 0u, {limit_speed_definition, 0}, {limit_speed_seat, 0}, 7u, 262144, 524288, 0, 32768, 0, 0u, 1u, 1u, {limit_speed_methods, 0}, {limit_speed_methods, 0}, 8900624u, 15416336u, 0, 16, 4, 11, 3},
    {"road bits on the motion being steered", {limit_speed_motion, 0}, {limit_speed_unit, 0}, 1048576, {limit_speed_navigator, 0}, 0, 2048u, {limit_speed_unit_navigator, 0}, 0u, {limit_speed_unit_motion, 0}, 0u, 0u, {limit_speed_definition, 0}, {limit_speed_seat, 0}, 9u, 262144, 524288, 0, 32768, 0, 0u, 1u, 1u, {limit_speed_methods, 0}, {limit_speed_methods, 0}, 8900624u, 15416336u, 0, 20, 3, 14, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LimitSpeedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LimitSpeedChange limit_speed_changes[] = {
    {limit_speed_motion, 17, 0x80},
    {limit_speed_motion, 18, 0xfe},
    {limit_speed_motion, 19, 0xff},
    {limit_speed_motion, 33, 0x80},
    {limit_speed_motion, 34, 0x01},
    {limit_speed_motion, 17, 0x55},
    {limit_speed_motion, 18, 0xfd},
    {limit_speed_motion, 19, 0xff},
    {limit_speed_motion, 33, 0xab},
    {limit_speed_motion, 34, 0x02},
    {limit_speed_motion, 18, 0xff},
    {limit_speed_motion, 19, 0xff},
    {limit_speed_motion, 34, 0x01},
    {limit_speed_motion, 18, 0xfc},
    {limit_speed_motion, 19, 0xff},
    {limit_speed_motion, 34, 0x04},
    {limit_speed_motion, 17, 0x80},
    {limit_speed_motion, 18, 0xff},
    {limit_speed_motion, 19, 0xff},
    {limit_speed_motion, 33, 0x80},
    {limit_speed_motion, 18, 0xff},
    {limit_speed_motion, 19, 0xff},
    {limit_speed_motion, 34, 0x01},
};
enum LimitSpeedCalled : uint8_t { limit_speed_calls_terrain_enabled, limit_speed_calls_terrain_factor, limit_speed_calls_terrain_present, limit_speed_calls_terrain_ground, limit_speed_calls_terrain_water };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LimitSpeedCall {
    LimitSpeedCalled called{};
    uint8_t argument_count{};
    LimitSpeedRef arguments[2]{};
    LimitSpeedRef result{};
};
inline constexpr LimitSpeedCall limit_speed_calls[] = {
    {limit_speed_calls_terrain_enabled, 1, {{limit_speed_navigator, 0}}, {-1, 1}},
    {limit_speed_calls_terrain_factor, 2, {{limit_speed_navigator, 0}, {-2, 0}}, {-1, 3141628}},
    {limit_speed_calls_terrain_enabled, 1, {{limit_speed_navigator, 0}}, {-1, 1}},
    {limit_speed_calls_terrain_present, 2, {{limit_speed_seat, 0}, {-1, 7}}, {-1, 1}},
    {limit_speed_calls_terrain_ground, 2, {{limit_speed_seat, 0}, {-1, 7}}, {-1, 393216}},
    {limit_speed_calls_terrain_enabled, 1, {{limit_speed_navigator, 0}}, {-1, 1}},
    {limit_speed_calls_terrain_present, 2, {{limit_speed_seat, 0}, {-1, 9}}, {-1, 1}},
    {limit_speed_calls_terrain_ground, 2, {{limit_speed_seat, 0}, {-1, 9}}, {-1, 32768}},
    {limit_speed_calls_terrain_enabled, 1, {{limit_speed_navigator, 0}}, {-1, 1}},
    {limit_speed_calls_terrain_present, 2, {{limit_speed_seat, 0}, {-1, 7}}, {-1, 1}},
    {limit_speed_calls_terrain_ground, 2, {{limit_speed_seat, 0}, {-1, 7}}, {-1, 0}},
    {limit_speed_calls_terrain_enabled, 1, {{limit_speed_navigator, 0}}, {-1, 1}},
    {limit_speed_calls_terrain_present, 2, {{limit_speed_seat, 0}, {-1, 7}}, {-1, 1}},
    {limit_speed_calls_terrain_ground, 2, {{limit_speed_seat, 0}, {-1, 7}}, {-1, 32768}},
    {limit_speed_calls_terrain_enabled, 1, {{limit_speed_navigator, 0}}, {-1, 1}},
    {limit_speed_calls_terrain_present, 2, {{limit_speed_seat, 0}, {-1, 9}}, {-1, 1}},
    {limit_speed_calls_terrain_ground, 2, {{limit_speed_seat, 0}, {-1, 9}}, {-1, 32768}},
};
// End of reference cases vqkqvxprmx.
// clang-format on

// clang-format off
// Reference cases, generated: set mjmgxvszhn, 36 cases. Do not edit by hand.
enum SteerTowardGoalBuffer : int8_t { steer_toward_goal_motion, steer_toward_goal_unit, steer_toward_goal_definition, steer_toward_goal_seat, steer_toward_goal_navigator, steer_toward_goal_methods, steer_toward_goal_route, steer_toward_goal_limits };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SteerTowardGoalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SteerTowardGoalCase {
    const char* name{};
    SteerTowardGoalRef motion_arg{};
    SteerTowardGoalRef unit_arg{};
    SteerTowardGoalRef motion_navigator{};
    int32_t motion_speed{};
    int16_t motion_turn{};
    int16_t motion_started_degrees{};
    int16_t motion_rest_heading{};
    uint16_t motion_flags{};
    SteerTowardGoalRef unit_motion{};
    uint16_t unit_heading{};
    SteerTowardGoalRef unit_definition{};
    SteerTowardGoalRef unit_seat{};
    uint32_t unit_script{};
    uint32_t unit_squad{};
    int32_t unit_speed_limit{};
    int32_t unit_pos_x{};
    int32_t unit_pos_z{};
    uint16_t unit_pitch{};
    int32_t definition_max_velocity{};
    int32_t definition_brake_rate{};
    int32_t definition_acceleration{};
    uint16_t definition_turn_rate{};
    uint16_t definition_turn_in_place_rate{};
    int32_t definition_water_multiplier{};
    int32_t definition_road_multiplier{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    SteerTowardGoalRef navigator_methods{};
    uint32_t methods_goal{};
    uint32_t methods_enabled{};
    uint32_t methods_route{};
    int32_t route_points[9]{};
    int32_t limits_scaled{};
    /// Index into steer_toward_goal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into steer_toward_goal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SteerTowardGoalCase steer_toward_goal_cases[] = {
    {"no goal, braking", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 500, 9, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 100000, 0, 0, 0u, 200000, 100, 5000, 5000u, 5000u, 0, 0, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 0, 0, 0, 0, 0, 0, 0}, 0, 0, 6, 0, 2},
    {"near aim, speeding up", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 6, 4, 2, 8},
    {"near aim, stopping distance reaches it", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -786432, 0, 0, -786432}, 196608, 10, 5, 10, 8},
    {"near aim, turning distance reaches it", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 200u, 200u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 3276800, 0, -1310720, 3276800, 0, -1310720}, 196608, 15, 15, 18, 9},
    {"near aim, brake held to a third of the limit", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 65536, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 131072, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -393216, 0, 0, -393216}, 196608, 30, 4, 27, 9},
    {"far aim pulled back five cells", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 60000u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {-655360, 0, 655360, 5898240, 0, -9830400, 5898240, 0, -9830400}, 196608, 34, 11, 36, 6},
    {"far aim pulled back one cell", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 32u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {-1310720, 0, 655360, 2621440, 0, -4587520, 2621440, 0, -4587520}, 196608, 45, 14, 42, 7},
    {"segment under one world unit", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 8000u, 8000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {1998848, 0, -7864320, 2031616, 0, -7897088, 2031616, 0, -7897088}, 196608, 59, 14, 49, 7},
    {"segment of one world unit", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 8000u, 8000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {1966080, 0, -7864320, 2031616, 0, -7864320, 2031616, 0, -7864320}, 196608, 73, 14, 56, 7},
    {"pull stops at the start of the segment", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 8000u, 8000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {3932160, 0, -13107200, 4063232, 0, -13238272, 4063232, 0, -13238272}, 196608, 87, 14, 63, 7},
    {"turn scaled by the road", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 2048u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 700u, 700u, 65536, 98304, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 1966080, 0, -3932160, 1966080, 0, -3932160}, 196608, 101, 14, 70, 9},
    {"turn scaled by the water", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 4096u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 700u, 700u, 32768, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, -1966080, 0, -3932160, -1966080, 0, -3932160}, 196608, 115, 16, 79, 9},
    {"no turn rate on the road", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 2048u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 0, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 1966080, 0, -3932160, 1966080, 0, -3932160}, 196608, 131, 4, 88, 9},
    {"heading wraps while turning", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 65300u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 212992, -98304, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {327680, 0, 524288, -2621440, 0, -3604480, -2621440, 0, -3604480}, 196608, 135, 15, 97, 9},
    {"far aim on a climb", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 9216u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 327680, 0, -19660800, 327680, 0, -19660800}, 196608, 150, 16, 106, 7},
    {"far aim, acceleration held to the limit", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 0, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 327680, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -19660800, 0, 0, -19660800}, 196608, 166, 3, 113, 5},
    {"far from the origin", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 26214400, -19660800, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {26214400, 0, -19136512, 28180480, 0, -23592960, 28180480, 0, -23592960}, 196608, 169, 14, 118, 9},
    {"brake of one", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 98304, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 1, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 183, 6, 127, 8},
    {"pulled aim inside twice the turning distance", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 26000u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -9830400, 0, 0, -9830400}, 196608, 189, 16, 135, 7},
    {"aim just past twice the turning distance", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 15500u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 205, 16, 142, 9},
    {"aim just inside twice the turning distance", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 16500u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 221, 17, 151, 9},
    {"one count left to turn", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 2u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 65536, 4096, 1u, 1u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -196608, 0, 0, -196608}, 196608, 238, 7, 160, 9},
    {"slope down 11", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 43008u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 245, 5, 169, 8},
    {"slope down 5", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 55296u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 250, 5, 177, 8},
    {"slope down 4", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 57344u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 255, 7, 185, 8},
    {"slope down 3", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 59392u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 262, 7, 193, 8},
    {"slope down 2", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 61440u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 269, 7, 201, 8},
    {"slope down 1", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 65535u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 276, 2, 209, 8},
    {"slope up 1", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 2048u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 278, 5, 217, 8},
    {"slope up 2", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 4096u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 283, 5, 225, 8},
    {"slope up 3", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 6144u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 288, 5, 233, 8},
    {"slope up 4", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 8192u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 293, 7, 241, 8},
    {"slope up 5", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 10240u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 300, 7, 249, 8},
    {"slope up 11", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 196608, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 22528u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -3932160}, 196608, 307, 7, 257, 8},
    {"third point far past the second", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -786432, 0, 0, -13107200}, 196608, 314, 4, 265, 8},
    {"third point behind a longer second", {steer_toward_goal_motion, 0}, {steer_toward_goal_unit, 0}, {steer_toward_goal_navigator, 0}, 131072, 0, 0, 0, 0u, {steer_toward_goal_motion, 0}, 0u, {steer_toward_goal_definition, 0}, {steer_toward_goal_seat, 0}, 7u, 7u, 196608, 0, 0, 0u, 196608, 8192, 4096, 1000u, 1000u, 65536, 65536, 1u, 1u, {steer_toward_goal_methods, 0}, 10342672u, 8900624u, 10615824u, {0, 0, 524288, 0, 0, -3932160, 0, 0, -262144}, 196608, 318, 5, 273, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SteerTowardGoalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SteerTowardGoalChange steer_toward_goal_changes[] = {
    {steer_toward_goal_motion, 16, 0x70},
    {steer_toward_goal_motion, 17, 0xfe},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 32, 0x90},
    {steer_toward_goal_motion, 36, 0x00},
    {steer_toward_goal_motion, 17, 0xf0},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 17, 0x20},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0xe0},
    {steer_toward_goal_motion, 34, 0x01},
    {steer_toward_goal_motion, 8, 0xc7},
    {steer_toward_goal_motion, 9, 0x0b},
    {steer_toward_goal_motion, 16, 0x1e},
    {steer_toward_goal_motion, 17, 0x20},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0xe0},
    {steer_toward_goal_motion, 34, 0x01},
    {steer_toward_goal_motion, 36, 0x38},
    {steer_toward_goal_motion, 37, 0xff},
    {steer_toward_goal_motion, 38, 0xbc},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0x38},
    {steer_toward_goal_unit, 127, 0xff},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 17, 0xf0},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 8, 0xde},
    {steer_toward_goal_motion, 9, 0x09},
    {steer_toward_goal_motion, 10, 0x01},
    {steer_toward_goal_motion, 16, 0xcd},
    {steer_toward_goal_motion, 17, 0x37},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 36, 0x7c},
    {steer_toward_goal_unit, 126, 0xdc},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0xdd},
    {steer_toward_goal_motion, 9, 0x26},
    {steer_toward_goal_motion, 16, 0x6b},
    {steer_toward_goal_motion, 17, 0xf1},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 36, 0x46},
    {steer_toward_goal_motion, 37, 0xfd},
    {steer_toward_goal_motion, 38, 0xfd},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0x46},
    {steer_toward_goal_unit, 127, 0xfd},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0x94},
    {steer_toward_goal_motion, 9, 0x86},
    {steer_toward_goal_motion, 16, 0x77},
    {steer_toward_goal_motion, 17, 0x01},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 36, 0xbe},
    {steer_toward_goal_motion, 37, 0xf5},
    {steer_toward_goal_motion, 38, 0xf2},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0xbe},
    {steer_toward_goal_unit, 127, 0xf5},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0x43},
    {steer_toward_goal_motion, 9, 0x80},
    {steer_toward_goal_motion, 16, 0xdb},
    {steer_toward_goal_motion, 17, 0xff},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 36, 0x05},
    {steer_toward_goal_motion, 37, 0xf6},
    {steer_toward_goal_motion, 38, 0xf2},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0x05},
    {steer_toward_goal_unit, 127, 0xf6},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0x45},
    {steer_toward_goal_motion, 9, 0x99},
    {steer_toward_goal_motion, 16, 0xc0},
    {steer_toward_goal_motion, 17, 0x06},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 36, 0x20},
    {steer_toward_goal_motion, 37, 0xf4},
    {steer_toward_goal_motion, 38, 0xf0},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0x20},
    {steer_toward_goal_unit, 127, 0xf4},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0x8a},
    {steer_toward_goal_motion, 9, 0x34},
    {steer_toward_goal_motion, 16, 0x8d},
    {steer_toward_goal_motion, 17, 0xea},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x18},
    {steer_toward_goal_motion, 36, 0xe6},
    {steer_toward_goal_motion, 37, 0xfb},
    {steer_toward_goal_motion, 38, 0xe6},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0xe6},
    {steer_toward_goal_unit, 127, 0xfb},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0x94},
    {steer_toward_goal_motion, 9, 0xf6},
    {steer_toward_goal_motion, 10, 0xff},
    {steer_toward_goal_motion, 11, 0xff},
    {steer_toward_goal_motion, 16, 0x18},
    {steer_toward_goal_motion, 17, 0x80},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x80},
    {steer_toward_goal_motion, 34, 0x01},
    {steer_toward_goal_motion, 36, 0x5e},
    {steer_toward_goal_motion, 37, 0x01},
    {steer_toward_goal_motion, 38, 0x1a},
    {steer_toward_goal_unit, 126, 0x5e},
    {steer_toward_goal_unit, 127, 0x01},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 34, 0x00},
    {steer_toward_goal_motion, 38, 0xe6},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0x22},
    {steer_toward_goal_motion, 9, 0xd9},
    {steer_toward_goal_motion, 10, 0xff},
    {steer_toward_goal_motion, 11, 0xff},
    {steer_toward_goal_motion, 16, 0x6b},
    {steer_toward_goal_motion, 17, 0xf1},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 36, 0xe8},
    {steer_toward_goal_motion, 37, 0x03},
    {steer_toward_goal_motion, 38, 0x28},
    {steer_toward_goal_unit, 126, 0xfc},
    {steer_toward_goal_unit, 127, 0x02},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0xc5},
    {steer_toward_goal_motion, 9, 0x03},
    {steer_toward_goal_motion, 16, 0x71},
    {steer_toward_goal_motion, 17, 0x66},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 32, 0x99},
    {steer_toward_goal_motion, 33, 0x99},
    {steer_toward_goal_motion, 34, 0x00},
    {steer_toward_goal_motion, 36, 0x45},
    {steer_toward_goal_motion, 37, 0xff},
    {steer_toward_goal_motion, 38, 0xff},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0x45},
    {steer_toward_goal_unit, 127, 0xff},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 34, 0x03},
    {steer_toward_goal_motion, 8, 0xc1},
    {steer_toward_goal_motion, 9, 0x33},
    {steer_toward_goal_motion, 16, 0x83},
    {steer_toward_goal_motion, 17, 0xf2},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 36, 0x18},
    {steer_toward_goal_motion, 37, 0xfc},
    {steer_toward_goal_motion, 38, 0xe6},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0x18},
    {steer_toward_goal_unit, 127, 0xfc},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 16, 0x01},
    {steer_toward_goal_motion, 17, 0x80},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 32, 0xff},
    {steer_toward_goal_motion, 33, 0x7f},
    {steer_toward_goal_motion, 8, 0x57},
    {steer_toward_goal_motion, 9, 0xb9},
    {steer_toward_goal_motion, 10, 0xfe},
    {steer_toward_goal_motion, 11, 0xff},
    {steer_toward_goal_motion, 16, 0xae},
    {steer_toward_goal_motion, 17, 0x5f},
    {steer_toward_goal_motion, 18, 0x01},
    {steer_toward_goal_motion, 33, 0xe0},
    {steer_toward_goal_motion, 34, 0x01},
    {steer_toward_goal_motion, 36, 0x18},
    {steer_toward_goal_motion, 37, 0xfc},
    {steer_toward_goal_motion, 38, 0x72},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0xa8},
    {steer_toward_goal_unit, 127, 0x61},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0xe5},
    {steer_toward_goal_motion, 9, 0xf8},
    {steer_toward_goal_motion, 10, 0xfd},
    {steer_toward_goal_motion, 11, 0xff},
    {steer_toward_goal_motion, 16, 0x62},
    {steer_toward_goal_motion, 17, 0x9f},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 36, 0x18},
    {steer_toward_goal_motion, 37, 0xfc},
    {steer_toward_goal_motion, 38, 0xab},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0xa4},
    {steer_toward_goal_unit, 127, 0x38},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 8, 0xc2},
    {steer_toward_goal_motion, 9, 0x21},
    {steer_toward_goal_motion, 10, 0xfe},
    {steer_toward_goal_motion, 11, 0xff},
    {steer_toward_goal_motion, 16, 0xcf},
    {steer_toward_goal_motion, 17, 0xd6},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0xe0},
    {steer_toward_goal_motion, 34, 0x01},
    {steer_toward_goal_motion, 36, 0x18},
    {steer_toward_goal_motion, 37, 0xfc},
    {steer_toward_goal_motion, 38, 0xa6},
    {steer_toward_goal_motion, 39, 0xff},
    {steer_toward_goal_unit, 126, 0x8c},
    {steer_toward_goal_unit, 127, 0x3c},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 34, 0x01},
    {steer_toward_goal_motion, 36, 0xff},
    {steer_toward_goal_motion, 37, 0xff},
    {steer_toward_goal_unit, 126, 0x01},
    {steer_toward_goal_unit, 305, 0x40},
    {steer_toward_goal_motion, 17, 0x40},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0xc0},
    {steer_toward_goal_motion, 34, 0x00},
    {steer_toward_goal_motion, 17, 0x40},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0xc0},
    {steer_toward_goal_motion, 34, 0x00},
    {steer_toward_goal_motion, 16, 0x9c},
    {steer_toward_goal_motion, 17, 0x59},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 32, 0x64},
    {steer_toward_goal_motion, 33, 0xa6},
    {steer_toward_goal_motion, 34, 0x01},
    {steer_toward_goal_motion, 16, 0x67},
    {steer_toward_goal_motion, 17, 0xe6},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 32, 0x99},
    {steer_toward_goal_motion, 33, 0x19},
    {steer_toward_goal_motion, 34, 0x02},
    {steer_toward_goal_motion, 16, 0x35},
    {steer_toward_goal_motion, 17, 0x73},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 32, 0xcb},
    {steer_toward_goal_motion, 33, 0x8c},
    {steer_toward_goal_motion, 34, 0x02},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 17, 0xc0},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x40},
    {steer_toward_goal_motion, 34, 0x02},
    {steer_toward_goal_motion, 17, 0x80},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x80},
    {steer_toward_goal_motion, 34, 0x01},
    {steer_toward_goal_motion, 17, 0x40},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0xc0},
    {steer_toward_goal_motion, 34, 0x00},
    {steer_toward_goal_motion, 16, 0x67},
    {steer_toward_goal_motion, 17, 0x66},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 32, 0x99},
    {steer_toward_goal_motion, 33, 0x99},
    {steer_toward_goal_motion, 34, 0x00},
    {steer_toward_goal_motion, 16, 0xce},
    {steer_toward_goal_motion, 17, 0x8c},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 32, 0x32},
    {steer_toward_goal_motion, 33, 0x73},
    {steer_toward_goal_motion, 34, 0x00},
    {steer_toward_goal_motion, 16, 0xce},
    {steer_toward_goal_motion, 17, 0x8c},
    {steer_toward_goal_motion, 18, 0xff},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 32, 0x32},
    {steer_toward_goal_motion, 33, 0x73},
    {steer_toward_goal_motion, 34, 0x00},
    {steer_toward_goal_motion, 17, 0xf0},
    {steer_toward_goal_motion, 18, 0xfd},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0x10},
    {steer_toward_goal_motion, 17, 0x20},
    {steer_toward_goal_motion, 18, 0xfe},
    {steer_toward_goal_motion, 19, 0xff},
    {steer_toward_goal_motion, 33, 0xe0},
    {steer_toward_goal_motion, 34, 0x01},
};
enum SteerTowardGoalCalled : uint8_t { steer_toward_goal_calls_goal_present, steer_toward_goal_calls_terrain_enabled, steer_toward_goal_calls_start_named_script, steer_toward_goal_calls_route_points, steer_toward_goal_calls_scaled_speed_limit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SteerTowardGoalCall {
    SteerTowardGoalCalled called{};
    uint8_t argument_count{};
    SteerTowardGoalRef arguments[9]{};
    SteerTowardGoalRef result{};
};
inline constexpr SteerTowardGoalCall steer_toward_goal_calls[] = {
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967228}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141616}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967293}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141616}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967282}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141616}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967282}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141616}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967280}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141616}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967270}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 26}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967270}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 40}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141616}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141616}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967270}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967154}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141616}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967211}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_start_named_script, 9, {{-1, 7}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4294967206}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
    {steer_toward_goal_calls_goal_present, 1, {{steer_toward_goal_navigator, 0}}, {-1, 1}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {steer_toward_goal_calls_route_points, 3, {{steer_toward_goal_navigator, 0}, {-2, 0}, {-1, 3}}, {-1, 0}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141628}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_scaled_speed_limit, 2, {{steer_toward_goal_unit, 0}, {-2, 0}}, {-1, 3141604}},
    {steer_toward_goal_calls_terrain_enabled, 1, {{steer_toward_goal_navigator, 0}}, {-1, 0}},
};
// End of reference cases mjmgxvszhn.
// clang-format on

struct FlightLog {
    struct Arg {
        int8_t buffer = -1;
        int64_t value = 0;
    };

    struct Call {
        BeginFlightCalled called{};
        uint8_t count = 0;
        Arg args[5]{};
    };

    Call calls[8]{};
    int count = 0;
    KingdomsUnit* unit = nullptr;

    void push(BeginFlightCalled called, const Arg* args, uint8_t argc) {
        if (count >= 8)
            return;
        Call& call = calls[count++];
        call.called = called;
        call.count = argc;
        for (uint8_t i = 0; i < argc && i < 5; ++i)
            call.args[i] = args[i];
    }
};

int64_t flight_word(int32_t value) {
    return static_cast<int64_t>(static_cast<uint32_t>(value));
}

void flight_clear(void* context, KingdomsUnit* unit, int32_t slots) {
    auto* log = static_cast<FlightLog*>(context);
    const FlightLog::Arg args[] = {{begin_flight_unit, 0}, {-1, flight_word(slots)}};
    OA_CHECK(unit == log->unit);
    log->push(begin_flight_calls_clear_weapon_busy, args, 2);
}

void flight_carry(
    const CarryLinks& links,
    KingdomsUnit& unit,
    KingdomsUnit* parent,
    int32_t piece,
    int32_t mode,
    int32_t flag
) {
    auto* log = static_cast<FlightLog*>(links.context);
    const FlightLog::Arg args[] = {
        {begin_flight_unit, 0},
        {-1, flight_word(parent ? 1 : 0)},
        {-1, flight_word(piece)},
        {-1, flight_word(mode)},
        {-1, flight_word(flag)},
    };
    OA_CHECK(&unit == log->unit);
    log->push(begin_flight_calls_send_carry_link, args, 5);
}

void flight_toggle(void* context, KingdomsUnit* unit, int32_t kind, int32_t value) {
    auto* log = static_cast<FlightLog*>(context);
    const FlightLog::Arg args[] = {
        {begin_flight_unit, 0}, {-1, flight_word(kind)}, {-1, flight_word(value)}
    };
    OA_CHECK(unit == log->unit);
    log->push(begin_flight_calls_toggle_activity, args, 3);
}

void flight_play(void* context, uint32_t script, const char* name, int32_t arg0, int32_t arg1) {
    auto* log = static_cast<FlightLog*>(context);
    OA_CHECK(std::strcmp(name, "BeginFlight") == 0);
    const FlightLog::Arg args[] = {
        {-1, flight_word(static_cast<int32_t>(script))},
        {-3, 0},
        {-1, flight_word(arg0)},
        {-1, flight_word(arg1)}
    };
    log->push(begin_flight_calls_play_and_post, args, 4);
}

void flight_post(void* context, KingdomsUnit* unit, const char* name) {
    auto* log = static_cast<FlightLog*>(context);
    OA_CHECK(unit == log->unit);
    OA_CHECK(std::strcmp(name, "BeginFlight") == 0);
    const FlightLog::Arg args[] = {{begin_flight_unit, 0}, {-3, 0}};
    log->push(begin_flight_calls_post_script_event, args, 2);
}

void flight_send(void* context, KingdomsUnit& unit, int32_t kind, int32_t active) {
    auto* log = static_cast<FlightLog*>(context);
    const FlightLog::Arg args[] = {
        {begin_flight_unit, 0}, {-1, flight_word(kind)}, {-1, flight_word(active)}
    };
    OA_CHECK(&unit == log->unit);
    log->push(begin_flight_calls_toggle_activity, args, 3);
}

void check_recorded_flights() {
    for (const BeginFlightCase& item : begin_flight_cases) {
        KingdomsUnit unit{};
        Motion motion{};
        unit.carrier = item.unit_carrier;
        unit.script = item.unit_script;
        motion.flags = item.motion_flags;
        FlightLog log;
        log.unit = &unit;
        GroundHooks hooks{};
        hooks.context = &log;
        hooks.clear_weapon_busy = flight_clear;
        hooks.carry.context = &log;
        hooks.send_carry_link = flight_carry;
        hooks.toggle_activity = flight_toggle;
        hooks.play_and_post = flight_play;
        hooks.post_script_event = flight_post;
        ClassMotionHooks class_hooks{};
        class_hooks.context = &log;
        class_hooks.send_activity = flight_send;
        const KingdomsGame game{};
        const UnitLinks links{};
        sim_begin_flight(
            unit,
            item.kept_second,
            item.kept_third,
            item.suppress,
            &motion,
            game,
            links,
            class_hooks,
            hooks
        );
        OA_CHECK(log.count == static_cast<int>(item.call_count));
        for (uint32_t index = 0; index < item.call_count && index < 8; ++index) {
            const BeginFlightCall& want = begin_flight_calls[item.first_call + index];
            const FlightLog::Call& got = log.calls[index];
            OA_CHECK(got.called == want.called);
            OA_CHECK(got.count == want.argument_count);
            for (uint8_t arg = 0; arg < want.argument_count && arg < 5; ++arg) {
                OA_CHECK(got.args[arg].buffer == want.arguments[arg].buffer);
                OA_CHECK(got.args[arg].value == want.arguments[arg].offset);
            }
            OA_CHECK(want.result.buffer == -1);
            OA_CHECK(want.result.offset == 0);
        }
        uint8_t image[sizeof(Motion)]{};
        uint8_t expect[sizeof(Motion)]{};
        std::memcpy(image, &motion, sizeof(Motion));
        std::memcpy(expect + offsetof(Motion, flags), &item.motion_flags, sizeof item.motion_flags);
        for (uint32_t change = 0; change < item.change_count; ++change) {
            const BeginFlightChange& byte = begin_flight_changes[item.first_change + change];
            OA_CHECK(byte.buffer == begin_flight_motion);
            OA_CHECK(byte.offset < sizeof expect);
            expect[byte.offset] = byte.value;
        }
        OA_CHECK(std::memcmp(image, expect, sizeof image) == 0);
        OA_CHECK(unit.carrier == item.unit_carrier);
        OA_CHECK(unit.script == item.unit_script);
    }
}

struct SpeedLog {
    const LimitSpeedCase* item = nullptr;
    uint32_t next = 0;
    KingdomsPlayer* seat = nullptr;
    const LiveNavigator* steered = nullptr;
    const LiveNavigator* unit_nav = nullptr;
};

const LimitSpeedCall& speed_call(SpeedLog* log) {
    const LimitSpeedCall& call = limit_speed_calls[log->item->first_call + log->next];
    ++log->next;
    return call;
}

int32_t speed_enabled(void* context, const LiveNavigator& navigator) {
    auto* log = static_cast<SpeedLog*>(context);
    const LimitSpeedCall& call = speed_call(log);
    OA_CHECK(call.called == limit_speed_calls_terrain_enabled);
    OA_CHECK(call.arguments[0].buffer == limit_speed_navigator);
    OA_CHECK(&navigator == log->steered);
    OA_CHECK(call.result.buffer == -1);
    return static_cast<int32_t>(call.result.offset);
}

int32_t speed_present(void* context, KingdomsPlayer* seat, int32_t squad) {
    auto* log = static_cast<SpeedLog*>(context);
    const LimitSpeedCall& call = speed_call(log);
    OA_CHECK(call.called == limit_speed_calls_terrain_present);
    OA_CHECK(call.arguments[0].buffer == limit_speed_seat);
    OA_CHECK(seat == log->seat);
    OA_CHECK(static_cast<int64_t>(squad) == call.arguments[1].offset);
    OA_CHECK(call.result.buffer == -1);
    return static_cast<int32_t>(call.result.offset);
}

int32_t speed_ground(void* context, KingdomsPlayer* seat, int32_t squad) {
    auto* log = static_cast<SpeedLog*>(context);
    const LimitSpeedCall& call = speed_call(log);
    OA_CHECK(call.called == limit_speed_calls_terrain_ground);
    OA_CHECK(seat == log->seat);
    OA_CHECK(static_cast<int64_t>(squad) == call.arguments[1].offset);
    OA_CHECK(call.result.buffer == -1);
    return static_cast<int32_t>(call.result.offset);
}

int32_t speed_water(void* context, KingdomsPlayer* seat, int32_t squad) {
    auto* log = static_cast<SpeedLog*>(context);
    const LimitSpeedCall& call = speed_call(log);
    OA_CHECK(call.called == limit_speed_calls_terrain_water);
    OA_CHECK(seat == log->seat);
    OA_CHECK(static_cast<int64_t>(squad) == call.arguments[1].offset);
    OA_CHECK(call.result.buffer == -1);
    return static_cast<int32_t>(call.result.offset);
}

int32_t* speed_factor(void* context, const LiveNavigator& navigator, int32_t* out) {
    auto* log = static_cast<SpeedLog*>(context);
    const LimitSpeedCall& call = speed_call(log);
    OA_CHECK(call.called == limit_speed_calls_terrain_factor);
    OA_CHECK(&navigator == log->unit_nav);
    *out = log->item->answers_factor;
    return out;
}

void check_recorded_speeds() {
    for (const LimitSpeedCase& item : limit_speed_cases) {
        Motion motion{};
        Motion other{};
        motion.navigator = 1;
        motion.speed = item.motion_speed;
        motion.flags = item.motion_flags;
        other.navigator = 1;
        other.flags = item.unit_motion_flags;
        KingdomsUnit unit{};
        unit.heading = item.unit_heading;
        unit.pitch = item.unit_pitch;
        unit.squad_index = item.unit_squad;
        unit.speed_limit = item.unit_speed_limit;
        KingdomsUnitDef definition{};
        definition.max_velocity = item.definition_max_velocity;
        definition.water_multiplier = item.definition_water_multiplier;
        definition.road_multiplier = item.definition_road_multiplier;
        definition.min_water_depth = item.definition_min_water_depth;
        definition.trait_flags = item.definition_trait_flags;
        KingdomsPlayer seat{};
        seat.occupied = item.seat_occupied;
        seat.status = item.seat_status;
        Motion* unit_motion = item.unit_motion.buffer == limit_speed_motion ? &motion : &other;
        LiveNavigator steered{};
        LiveNavigator unit_nav{};
        const LiveNavigator& unit_nav_ref = unit_motion == &motion ? steered : unit_nav;
        SpeedLog log;
        log.item = &item;
        log.seat = &seat;
        log.steered = &steered;
        log.unit_nav = &unit_nav_ref;
        GroundHooks hooks{};
        hooks.context = &log;
        hooks.terrain_enabled = speed_enabled;
        hooks.terrain_present = speed_present;
        hooks.terrain_ground = speed_ground;
        hooks.terrain_water = speed_water;
        hooks.terrain_factor = speed_factor;
        uint8_t before[sizeof(Motion)]{};
        std::memcpy(before, &motion, sizeof(Motion));
        sim_limit_speed_by_pitch(
            motion, unit, unit_motion, definition, &seat, item.delta, steered, unit_nav_ref, hooks
        );
        OA_CHECK(log.next == item.call_count);
        uint8_t after[sizeof(Motion)]{};
        std::memcpy(after, &motion, sizeof(Motion));
        for (uint32_t change = 0; change < item.change_count; ++change) {
            const LimitSpeedChange& byte = limit_speed_changes[item.first_change + change];
            OA_CHECK(byte.buffer == limit_speed_motion);
            OA_CHECK(byte.offset < sizeof before);
            before[byte.offset] = byte.value;
        }
        OA_CHECK(std::memcmp(after, before, sizeof after) == 0);
    }
}

/// What one recorded steer has asked for. `next` counts its calls.
struct SteerLog {
    const SteerTowardGoalCase* item = nullptr;
    uint32_t next = 0;
    const LiveNavigator* navigator = nullptr;
    const KingdomsUnit* unit = nullptr;
};

/// Takes the next recorded call, which must be to `called`.
const SteerTowardGoalCall& steer_recorded_call(SteerLog& log, SteerTowardGoalCalled called) {
    static constexpr SteerTowardGoalCall none{};
    OA_CHECK(log.next < log.item->call_count);
    if (log.next >= log.item->call_count)
        return none;
    const SteerTowardGoalCall& call = steer_toward_goal_calls[log.item->first_call + log.next];
    ++log.next;
    OA_CHECK(call.called == called);
    return call;
}

int32_t
steer_recorded_answer(SteerLog& log, const LiveNavigator& navigator, SteerTowardGoalCalled called) {
    const auto& call = steer_recorded_call(log, called);
    OA_CHECK(call.arguments[0].buffer == steer_toward_goal_navigator);
    OA_CHECK(&navigator == log.navigator);
    return static_cast<int32_t>(call.result.offset);
}

int32_t steer_recorded_goal(void* context, const LiveNavigator& navigator) {
    return steer_recorded_answer(
        *static_cast<SteerLog*>(context), navigator, steer_toward_goal_calls_goal_present
    );
}

int32_t steer_recorded_enabled(void* context, const LiveNavigator& navigator) {
    return steer_recorded_answer(
        *static_cast<SteerLog*>(context), navigator, steer_toward_goal_calls_terrain_enabled
    );
}

void steer_recorded_route(
    void* context, const LiveNavigator& navigator, RouteSpan* out, int32_t count
) {
    auto& log = *static_cast<SteerLog*>(context);
    const auto& call = steer_recorded_call(log, steer_toward_goal_calls_route_points);
    OA_CHECK(&navigator == log.navigator);
    OA_CHECK(call.arguments[2].offset == count);
    const auto& points = log.item->route_points;
    out->from = {points[0], points[1], points[2]};
    out->to = {points[3], points[4], points[5]};
    out->after = count == 3 ? WorldPoint{points[6], points[7], points[8]} : out->to;
}

int32_t* steer_recorded_limit(void* context, KingdomsUnit* unit, int32_t* out) {
    auto& log = *static_cast<SteerLog*>(context);
    steer_recorded_call(log, steer_toward_goal_calls_scaled_speed_limit);
    OA_CHECK(unit == log.unit);
    *out = log.item->limits_scaled;
    return out;
}

int32_t steer_recorded_script(
    void* context,
    uint32_t script,
    const char* name,
    uint32_t,
    int32_t,
    int32_t,
    int32_t degrees,
    int32_t,
    int32_t,
    int32_t
) {
    auto& log = *static_cast<SteerLog*>(context);
    const auto& call = steer_recorded_call(log, steer_toward_goal_calls_start_named_script);
    OA_CHECK(call.arguments[0].offset == script);
    OA_CHECK(std::strcmp(name, "TurnDirection") == 0);
    OA_CHECK(static_cast<int32_t>(call.arguments[5].offset) == degrees);
    return static_cast<int32_t>(call.result.offset);
}

/// Runs each recorded steer and checks its calls and every byte it left.
///
/// The third route point is the same place as the second except in the last two cases.
void check_recorded_steers() {
    for (const SteerTowardGoalCase& item : steer_toward_goal_cases) {
        Motion motion{};
        if (item.motion_navigator.buffer == steer_toward_goal_navigator)
            motion.navigator = 1;
        motion.speed = item.motion_speed;
        motion.turn = item.motion_turn;
        motion.started_degrees = item.motion_started_degrees;
        motion.rest_heading = item.motion_rest_heading;
        motion.flags = item.motion_flags;
        KingdomsUnit unit{};
        unit.heading = item.unit_heading;
        unit.pitch = item.unit_pitch;
        unit.pos_x = item.unit_pos_x;
        unit.pos_z = item.unit_pos_z;
        unit.script = item.unit_script;
        unit.squad_index = item.unit_squad;
        unit.speed_limit = item.unit_speed_limit;
        KingdomsUnitDef definition{};
        definition.max_velocity = item.definition_max_velocity;
        definition.brake_rate = item.definition_brake_rate;
        definition.acceleration = item.definition_acceleration;
        definition.turn_rate = item.definition_turn_rate;
        definition.turn_in_place_rate = item.definition_turn_in_place_rate;
        definition.water_multiplier = item.definition_water_multiplier;
        definition.road_multiplier = item.definition_road_multiplier;
        KingdomsPlayer seat{};
        seat.occupied = item.seat_occupied;
        seat.status = item.seat_status;
        LiveNavigator navigator{};
        SteerLog log{&item, 0, &navigator, &unit};
        GroundHooks hooks{};
        hooks.context = &log;
        hooks.goal_present = steer_recorded_goal;
        hooks.terrain_enabled = steer_recorded_enabled;
        hooks.read_route = steer_recorded_route;
        hooks.scaled_speed_limit = steer_recorded_limit;
        ScriptCallHooks scripts{};
        scripts.context = &log;
        scripts.start_named_script = steer_recorded_script;
        OA_CHECK(item.motion_arg.buffer == steer_toward_goal_motion);
        OA_CHECK(item.unit_motion.buffer == steer_toward_goal_motion);
        OA_CHECK(item.unit_seat.buffer == steer_toward_goal_seat);
        uint8_t motion_expected[sizeof(Motion)]{};
        std::memcpy(motion_expected, &motion, sizeof(Motion));
        uint8_t unit_expected[sizeof(KingdomsUnit)]{};
        std::memcpy(unit_expected, &unit, sizeof(KingdomsUnit));
        for (uint32_t change = 0; change < item.change_count; ++change) {
            const SteerTowardGoalChange& byte =
                steer_toward_goal_changes[item.first_change + change];
            const bool on_unit = byte.buffer == steer_toward_goal_unit;
            OA_CHECK(on_unit || byte.buffer == steer_toward_goal_motion);
            OA_CHECK(byte.offset < (on_unit ? sizeof unit_expected : sizeof motion_expected));
            (on_unit ? unit_expected : motion_expected)[byte.offset] = byte.value;
        }
        sim_steer_toward_goal(
            motion, unit, &motion, definition, &seat, navigator, navigator, hooks, scripts
        );
        OA_CHECK(log.next == item.call_count);
        OA_CHECK(std::memcmp(&motion, motion_expected, sizeof(Motion)) == 0);
        OA_CHECK(std::memcmp(&unit, unit_expected, sizeof(KingdomsUnit)) == 0);
    }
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

    Bench suppressed;
    Motion suppressed_motion{};
    suppressed_motion.flags = 0;
    sim_begin_flight(
        suppressed.unit,
        0,
        0,
        2,
        &suppressed_motion,
        game,
        links,
        class_hooks_for(suppressed.seen),
        all_hooks(suppressed.seen)
    );
    OA_CHECK(suppressed.seen.count == 2);
    expect_name(suppressed.seen, 0, "clear_weapon_busy");
    expect_name(suppressed.seen, 1, "toggle_activity");
    OA_CHECK(suppressed_motion.flags == 0);

    Bench masked;
    Motion masked_motion{};
    masked_motion.flags = 0x0805;
    sim_begin_flight(
        masked.unit,
        0,
        0,
        1,
        &masked_motion,
        game,
        links,
        class_hooks_for(masked.seen),
        all_hooks(masked.seen)
    );
    OA_CHECK(masked.seen.count == 3);
    expect_name(masked.seen, 0, "clear_weapon_busy");
    expect_name(masked.seen, 1, "toggle_activity");
    expect_name(masked.seen, 2, "send_activity");
    OA_CHECK(masked.seen.sent_kind == 1);
    OA_CHECK(masked.seen.sent_active == 1);
    OA_CHECK(masked_motion.flags == 0x0806);

    Bench staying;
    Motion staying_motion{};
    staying_motion.flags = 0x0802;
    sim_begin_flight(
        staying.unit,
        0,
        0,
        1,
        &staying_motion,
        game,
        links,
        class_hooks_for(staying.seen),
        all_hooks(staying.seen)
    );
    OA_CHECK(staying.seen.count == 2);
    expect_name(staying.seen, 0, "clear_weapon_busy");
    expect_name(staying.seen, 1, "toggle_activity");
    OA_CHECK(staying_motion.flags == 0x0802);
}

void steer_goal(Bench& bench, Motion* unit_motion) {
    const LiveNavigator& unit_nav =
        unit_motion == &bench.motion ? bench.navigator : bench.unit_navigator;
    sim_steer_toward_goal(
        bench.motion,
        bench.unit,
        unit_motion,
        bench.def,
        &bench.seat,
        bench.navigator,
        unit_nav,
        all_hooks(bench.seen),
        bench.scripts
    );
}

void prepare_goal(Bench& bench) {
    bench.motion.navigator = 1;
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
    bench.scripts.context = &bench.seen;
    bench.scripts.start_named_script = start_script;
}

void check_steer_cases() {
    Bench coast;
    coast.motion.navigator = 1;
    coast.seen.goal = 0;
    coast.motion.speed = 500;
    coast.def.brake_rate = 100;
    coast.unit.speed_limit = 100000;
    steer_goal(coast, &coast.motion);
    expect_velocity(coast.motion, 400, 0, 0, -400);
    OA_CHECK(coast.motion.turn == 0);
    OA_CHECK(coast.unit.heading == 0);

    Bench cleared;
    cleared.motion.navigator = 1;
    cleared.seen.goal = 0;
    cleared.motion.speed = 500;
    cleared.motion.turn = 9;
    cleared.def.brake_rate = 0;
    cleared.unit.speed_limit = 100000;
    steer_goal(cleared, &cleared.motion);
    OA_CHECK(cleared.motion.turn == 0);
    OA_CHECK(cleared.motion.speed == 500);

    Bench one_place;
    one_place.motion.navigator = 1;
    one_place.seen.goal = 0;
    one_place.motion.flags = 0x10;
    one_place.motion.rest_heading = 1;
    one_place.def.turn_rate = 5000;
    one_place.def.turn_in_place_rate = 0;
    one_place.unit.speed_limit = 100000;
    steer_goal(one_place, &one_place.motion);
    OA_CHECK(one_place.motion.turn == 0);
    OA_CHECK(one_place.unit.heading == 0);

    Bench face;
    face.motion.navigator = 1;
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
    stand.motion.navigator = 1;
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

    Bench road_turn;
    road_turn.motion.navigator = 1;
    road_turn.seen.goal = 0;
    road_turn.motion.flags = 0x10;
    road_turn.other.flags = 0x800;
    road_turn.motion.speed = 50;
    road_turn.motion.rest_heading = 100;
    road_turn.def.brake_rate = 100;
    road_turn.def.turn_rate = 5000;
    road_turn.def.turn_in_place_rate = 50;
    road_turn.def.road_multiplier = 0x8000;
    road_turn.unit.heading = 40;
    road_turn.unit.speed_limit = 100000;
    steer_goal(road_turn, &road_turn.other);
    OA_CHECK(road_turn.motion.turn == 25);
    OA_CHECK(road_turn.unit.heading == 65);
    OA_CHECK(road_turn.motion.speed == 0);

    Bench plain_turn;
    plain_turn.motion.navigator = 1;
    plain_turn.seen.goal = 0;
    plain_turn.motion.flags = 0x810;
    plain_turn.other.flags = 0;
    plain_turn.motion.speed = 50;
    plain_turn.motion.rest_heading = 100;
    plain_turn.def.brake_rate = 100;
    plain_turn.def.turn_rate = 5000;
    plain_turn.def.turn_in_place_rate = 50;
    plain_turn.def.road_multiplier = 0x8000;
    plain_turn.unit.heading = 40;
    plain_turn.unit.speed_limit = 100000;
    steer_goal(plain_turn, &plain_turn.other);
    OA_CHECK(plain_turn.motion.turn == 50);
    OA_CHECK(plain_turn.unit.heading == 90);
    OA_CHECK(plain_turn.motion.speed == 0);

    Bench road_brake;
    road_brake.motion.navigator = 1;
    road_brake.seen.goal = 0;
    road_brake.other.flags = 0x800;
    road_brake.def.road_multiplier = 0x20000;
    road_brake.motion.speed = 500;
    road_brake.def.brake_rate = 100;
    road_brake.unit.speed_limit = 100000;
    steer_goal(road_brake, &road_brake.other);
    OA_CHECK(road_brake.motion.speed == 300);

    Bench moving_face;
    moving_face.motion.navigator = 1;
    moving_face.seen.goal = 0;
    moving_face.motion.flags = 0x10;
    moving_face.motion.speed = 500;
    moving_face.motion.rest_heading = 100;
    moving_face.def.brake_rate = 100;
    moving_face.def.turn_rate = 5000;
    moving_face.def.turn_in_place_rate = 5000;
    moving_face.unit.heading = 40;
    moving_face.unit.speed_limit = 100000;
    steer_goal(moving_face, &moving_face.motion);
    OA_CHECK(moving_face.motion.speed == 400);
    OA_CHECK(moving_face.unit.heading == 40);
    OA_CHECK(moving_face.motion.turn == 0);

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

    Bench unit_span;
    prepare_goal(unit_span);
    unit_span.seen.spans[0].from.x = 0x10000;
    unit_span.seen.spans[0].from.z = -0x600000;
    unit_span.seen.spans[0].to.x = 0;
    unit_span.seen.spans[0].to.z = -0x600000;
    unit_span.seen.spans[1].from.z = -10;
    unit_span.seen.spans[1].to.z = -100;
    steer_goal(unit_span, &unit_span.motion);
    OA_CHECK(unit_span.motion.turn == -109);
    OA_CHECK(unit_span.unit.heading == 65427);
    expect_velocity(unit_span.motion, 4000, 49, 0, -4000);

    Bench one_count;
    prepare_goal(one_count);
    one_count.unit.heading = 65535;
    one_count.other.flags = 0x800;
    one_count.def.road_multiplier = 0;
    one_count.def.turn_rate = 5000;
    one_count.seen.spans[0].to.z = -1000;
    one_count.seen.spans[1].to.z = -1000;
    steer_goal(one_count, &one_count.other);
    OA_CHECK(one_count.motion.turn == 0);
    OA_CHECK(one_count.unit.heading == 65535);

    Bench short_span;
    prepare_goal(short_span);
    short_span.seen.spans[0].from.x = 0xffff;
    short_span.seen.spans[0].from.z = -0x600000;
    short_span.seen.spans[0].to.x = 0;
    short_span.seen.spans[0].to.z = -0x600000;
    short_span.seen.spans[1].from.z = -10;
    short_span.seen.spans[1].to.z = -100;
    steer_goal(short_span, &short_span.motion);
    OA_CHECK(short_span.motion.turn == 0);
    OA_CHECK(short_span.unit.heading == 0);
    expect_velocity(short_span.motion, 4000, 0, 0, -4000);

    Bench far_brake;
    prepare_goal(far_brake);
    far_brake.seen.spans[0].to.z = -1000;
    far_brake.seen.spans[1].from.z = -10;
    far_brake.seen.spans[1].to.z = -0x200000;
    steer_goal(far_brake, &far_brake.motion);
    OA_CHECK(far_brake.motion.speed == 4000);

    Bench wide;
    prepare_goal(wide);
    wide.motion.speed = 0x10000;
    wide.def.turn_rate = 1000;
    wide.unit.heading = 0xC000;
    wide.def.max_velocity = 0x200000;
    wide.unit.speed_limit = 0x200000;
    wide.seen.spans[0].to.z = -0x400000;
    wide.seen.spans[1].from.z = -10;
    wide.seen.spans[1].to.z = -0x400000;
    steer_goal(wide, &wide.motion);
    OA_CHECK(wide.seen.script_starts == 1);
    OA_CHECK(std::strcmp(wide.seen.script_name, "TurnDirection") == 0);
    OA_CHECK(wide.seen.script_degrees == 90);
    OA_CHECK(wide.motion.turn == 1000);
    OA_CHECK(wide.unit.heading == 50152);
    OA_CHECK(wide.motion.started_degrees == 90);
    expect_velocity(wide.motion, 64536, 64229, 0, -6326);

    Bench lookahead_pull;
    prepare_goal(lookahead_pull);
    lookahead_pull.motion.flags = 0x20;
    lookahead_pull.motion.speed = 0x10000;
    lookahead_pull.def.turn_rate = 1000;
    lookahead_pull.unit.heading = 31000;
    lookahead_pull.def.max_velocity = 0x200000;
    lookahead_pull.unit.speed_limit = 0x200000;
    lookahead_pull.seen.spans[0].from.z = -0x3ffff6;
    lookahead_pull.seen.spans[0].to.z = -0x400000;
    lookahead_pull.seen.spans[1].from.z = -0x300000;
    lookahead_pull.seen.spans[1].to.z = -0x700000;
    steer_goal(lookahead_pull, &lookahead_pull.motion);
    OA_CHECK(lookahead_pull.seen.script_starts == 1);
    OA_CHECK(lookahead_pull.seen.script_degrees == -170);
    OA_CHECK(lookahead_pull.motion.turn == -1000);
    OA_CHECK(lookahead_pull.unit.heading == 30000);
    expect_velocity(lookahead_pull.motion, 70536, -18814, 0, 67979);
    OA_CHECK(lookahead_pull.seen.scaled_calls == 2);
}

struct SteerBind {
    Bench* bench{};
    Motion* unit_motion{};
};

void bound_steer(void* context, Motion& motion, KingdomsUnit& unit) {
    auto* bind = static_cast<SteerBind*>(context);
    Bench& bench = *bind->bench;
    const LiveNavigator& unit_nav =
        bind->unit_motion == &bench.motion ? bench.navigator : bench.unit_navigator;
    sim_steer_toward_goal(
        motion,
        unit,
        bind->unit_motion,
        bench.def,
        &bench.seat,
        bench.navigator,
        unit_nav,
        all_hooks(bench.seen),
        bench.scripts
    );
}

void check_steer_binds() {
    Bench coast;
    coast.motion.navigator = 1;
    coast.seen.goal = 0;
    coast.motion.speed = 500;
    coast.def.brake_rate = 100;
    coast.unit.speed_limit = 100000;
    SteerBind bind{&coast, &coast.motion};
    bound_steer(&bind, coast.motion, coast.unit);
    expect_velocity(coast.motion, 400, 0, 0, -400);
}

void check_shared_names() {
    bool sift = false;
    bool grow = false;
    for (const std::string_view name : not_implemented_routines()) {
        if (name == "path_sift_heap_down")
            sift = true;
        if (name == "path_grow_node_heap")
            grow = true;
    }
    OA_CHECK(!sift);
    OA_CHECK(!grow);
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

void call_null_motion() {
    Motion motion{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    Seen seen{};
    LiveNavigator navigator{};
    unit.speed_limit = 1000;
    sim_limit_speed_by_pitch(
        motion, unit, nullptr, def, nullptr, 1, navigator, navigator, all_hooks(seen)
    );
}

void call_null_navigator() {
    Bench bench;
    prepare_goal(bench);
    bench.motion.navigator = 0;
    steer_goal(bench, &bench.motion);
}

void call_null_seat() {
    Bench bench;
    bench.motion.navigator = 1;
    bench.seen.terrain_on = 1;
    sim_limit_speed_by_pitch(
        bench.motion,
        bench.unit,
        &bench.motion,
        bench.def,
        nullptr,
        1,
        bench.navigator,
        bench.navigator,
        all_hooks(bench.seen)
    );
}

void call_unset_goal() {
    Bench bench;
    prepare_goal(bench);
    GroundHooks hooks = all_hooks(bench.seen);
    hooks.goal_present = nullptr;
    sim_steer_toward_goal(
        bench.motion,
        bench.unit,
        &bench.motion,
        bench.def,
        &bench.seat,
        bench.navigator,
        bench.navigator,
        hooks,
        bench.scripts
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
        bench.motion,
        bench.unit,
        &bench.motion,
        bench.def,
        &bench.seat,
        bench.navigator,
        bench.navigator,
        hooks,
        bench.scripts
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

// A non-null carrier must start at a real slot in the owning pool.
// Keep backing space beyond the window so both limits are checked by the owner.
void detach_with_bad_carrier(uint32_t slot, uint32_t play) {
    using namespace oa::kingdoms;
    KingdomsUnit units[3]{};
    KingdomsGame game{};
    game.unit_array_begin = 4096;
    game.unit_array_end = 4096 + sizeof(KingdomsUnit);
    units[1].slot_index = 1;
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[1].carrier = game.unit_array_begin + slot * static_cast<uint32_t>(sizeof(KingdomsUnit));
    CarryLinks links{};
    links.game = &game;
    links.units = {units, 2};
    links.grid_cell = [](void*, const KingdomsUnit&) {
        static sim::map::GridCell cell{};
        return &cell;
    };
    links.motion = [](void*, oa_ref32) {
        static Motion motion{};
        return &motion;
    };
    links.seat = [](void*, oa_ref32) -> const KingdomsPlayer* {
        static KingdomsPlayer seat{};
        return &seat;
    };
    links.refresh = [](void*, KingdomsUnit&) {};
    const KingdomsCarryRecord record{OA_KINGDOMS_NET_CARRY_LINK, {1, 0}, {}, -1, 2};
    net_handle_carry_link(links, record, play);
}

void call_short_sight_grid() {
    namespace movement = oa::kingdoms::sim::movement;
    KingdomsGame game{};
    game.periodic_seat = 0;
    KingdomsPlayer seat{};
    seat.los_pitch = 4;
    seat.los_rows = 4;
    KingdomsUnit unit{};
    unit.motion = 1;
    unit.pos_x = 48 << 16;
    unit.pos_z = 64 << 16;
    KingdomsUnitDef def{};
    def.trait_flags = OA_KINGDOMS_TRAIT_FLOATER;
    def.min_water_depth = 1;
    def.sight_distance = 32;
    def.speed_byte = 1;
    Motion motion{};
    movement::Navigator nav{};
    uint16_t grid[16]{};
    movement::RouteSurvey survey{};
    survey.sight = std::span<const uint16_t>(grid, 5);
    survey.probe = [](void*, KingdomsUnit&, const KingdomsPlayer&, const movement::WorldPoint&) {
        return 5;
    };
    movement::movement_step_around_cells(motion, unit, def, seat, game, &nav, survey);
}

void check_ends() {
    expect_program_end("not implemented: movement sight grid\n", call_short_sight_grid);
    expect_program_end("not implemented: carry reference\n", [] { detach_with_bad_carrier(0, 0); });
    expect_program_end("not implemented: carry unit\n", [] { detach_with_bad_carrier(2, 1); });
    // With no sound the old carrier is never read outside the pool.
    detach_with_bad_carrier(2, 0);
    expect_program_end("sim_limit_speed_by_pitch: unit.motion\n", call_null_motion);
    expect_program_end("sim_steer_toward_goal: motion.navigator\n", call_null_navigator);
    expect_program_end("sim_limit_speed_by_pitch: unit.seat\n", call_null_seat);
    expect_program_end("not implemented: goal_present\n", call_unset_goal);
    expect_program_end("not implemented: scaled_speed_limit\n", call_unset_scaled);
    expect_program_end("not implemented: clear_weapon_busy\n", call_unset_clear);
    expect_program_end("not implemented: send_activity\n", call_unset_send);
    expect_program_end("sim_begin_flight: unit.motion\n", call_flight_null);
}
#endif

// clang-format off
// Reference cases, generated: set gvxrpzxwxs, 44 cases. Do not edit by hand.
struct SegmentOffsetCase {
    int32_t ax{};
    int32_t az{};
    int32_t bx{};
    int32_t bz{};
    int32_t x{};
    int32_t z{};
    int32_t result{};
};
inline constexpr SegmentOffsetCase segment_offset_cases[] = {
    {0, 0, 524288, 0, 262144, 196608, 9},
    {0, 0, 0, 0, 196608, 262144, 25},
    {65536, 589824, 65536, -589824, 524288, 65536, 49},
    {0, 0, 655360, 655360, 524288, -131072, 50},
    {196608, -589824, 5046272, -1572864, 7340032, 6553600, 16507},
    {0, 0, 65536, -65536, 65536, 65536, 2},
    {0, 0, 65536, 131072, 393216, 393216, 7},
    {0, 0, 131072, 196608, 65536, 65536, 0},
    {65536, 65536, 65536, 131072, -65536, 196608, 4},
    {1042266519, -1518330925, 1042266519, -1518330925, -775323361, -984426042, 835556396},
    {-1410502517, 381171349, -1187918683, -1037925758, 1556165212, -1277293486, 1664614990},
    {-20506176, -572603047, 1115699071, 1496883273, 1576550602, 1601178554, 29140755},
    {2053996555, -43899082, -971791428, 1784536943, 1938780982, -2145158139, 803765197},
    {-1444811378, 1338166069, -1444811378, 718858708, 81966637, 1858329168, 542740129},
    {-449528796, -2020870850, -1723254099, 1396653315, 1701184110, 862872771, 2126886806},
    {643297516, 2134000624, -1224332111, 2134000624, -1562143152, 820870017, 401472670},
    {-425559643, -1735812928, 307401175, -399337173, 142814950, -1742227125, 58541929},
    {-1499224944, 772538421, -1499224944, -1775903584, 1405641486, -1299057644, 449917376},
    {1986648920, -812447889, -1580757893, -391561939, -403326487, -1526804841, 227951121},
    {-1382089319, 1908471009, 2030790992, -675928580, 1002574485, 1833832991, 443466877},
    {-2100083631, 305173200, -1594644129, 63410746, 1935805081, -361025462, 302851548},
    {250494910, -1741195636, 250494910, -1741195636, -1751142903, 1701475818, 1101978620},
    {-64061371, -619899079, -99183967, -805317312, -1160571986, -1133162569, 224445072},
    {-1496685948, -1635065618, -1085034946, -85818030, -438945247, 1823109454, 4193887},
    {1067156150, 681318281, 47329427, 506639447, 167878315, -1100317643, 599211674},
    {-1242180790, -292655792, -1242180790, 980188637, 662253291, 1441406585, 844446283},
    {-790986025, -496289776, -1402163323, -1383602519, 1422915702, -1912496461, 1606295273},
    {715120438, -1941345237, -390684130, -1941345237, 1231509956, -2087854371, 4997692},
    {-305355396, -2062999925, -1470414375, 369698773, -313035232, -1746204042, 3929345},
    {1857427444, -1694271059, 1857427444, 1946691908, -430343436, -1365858635, 938036817},
    {-1347664680, 817679720, 2144972242, -1172700027, -1887175407, 272753203, 127694183},
    {-536286795, 973454612, -1381937403, 474478957, 1952759620, 1028609202, 345059859},
    {-450302680, -146922132, 1444937229, 2051624157, -1872168687, 1348897324, 981921986},
    {469781432, 1482814502, 469781432, 1482814502, -2029953149, 973927957, 810675791},
    {-1373342629, -1570033116, -1252585318, 1261409445, -1765547267, 1955334635, 68413462},
    {456980666, 1077918422, 1502574603, -564789161, 1686219803, 2067776815, 572815612},
    {-501219984, -970517934, -648122389, -1430107788, -1226150358, 1524235961, 489576317},
    {841328730, -2111473413, 841328730, -1887718537, 1702635066, -1927191947, 172725088},
    {-156403691, 843939080, -1076106241, 1510074412, 264951521, 561895382, 81783},
    {1898810320, -809595767, -224991824, -809595767, -818636552, 725744592, 548844695},
    {-485357124, -1732157952, 1198052192, 568744472, 1420494275, -535349066, 160960860},
    {-1584414686, 1343487137, -1584414686, -1306019859, -1116854034, 297723656, 50899796},
    {-981759191, 1301730032, -2125867682, -244478964, 1458960287, -64758869, 1792698121},
    {924354117, 1701234550, -2065885568, -1463358099, -1218801946, 2004994237, 726443559},
};
// End of reference cases gvxrpzxwxs.

// clang-format on

void check_segment_offsets() {
    for (const auto& row : segment_offset_cases) {
        const RouteSpan line{{row.ax, 0, row.az}, {row.bx, 0, row.bz}};
        OA_CHECK(movement_segment_offset(line, {row.x, 0, row.z}) == row.result);
    }
}

// clang-format off
// Reference cases, generated: set vkmwwtmmxs, 17 cases. Do not edit by hand.
enum OccupiedCellBuffer : int8_t { occupied_cell_game, occupied_cell_units, occupied_cell_motion, occupied_cell_other, occupied_cell_seat, occupied_cell_peer, occupied_cell_defn, occupied_cell_orders, occupied_cell_end, occupied_cell_nil, occupied_cell_node };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OccupiedCellRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OccupiedCellCase {
    const char* name{};
    OccupiedCellRef unit{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    OccupiedCellRef game_base{};
    OccupiedCellRef game_last{};
    uint16_t units_slot{};
    OccupiedCellRef units_motion{};
    int16_t units_width{};
    int16_t units_height{};
    uint16_t units_heading{};
    OccupiedCellRef units_definition{};
    OccupiedCellRef units_seat{};
    int32_t units_limit{};
    uint32_t units_flags{};
    OccupiedCellRef units_other_motion{};
    uint16_t units_other_heading{};
    OccupiedCellRef units_other_seat{};
    uint32_t units_other_flags{};
    int32_t motion_speed{};
    uint16_t motion_terrain{};
    int32_t other_speed{};
    OccupiedCellRef seat_table{};
    OccupiedCellRef end_first{};
    OccupiedCellRef end_root{};
    OccupiedCellRef end_last{};
    uint8_t end_nil{};
    uint8_t nil_nil{};
    OccupiedCellRef node_up{};
    OccupiedCellRef node_right{};
    uint16_t node_slot{};
    uint32_t initialized{};
    OccupiedCellRef match{};
    OccupiedCellRef ordinary{};
    OccupiedCellRef gates{};
    uint32_t regular{};
    uint32_t gate{};
    int32_t result{};
    bool initialized_written{};
    uint32_t initialized_after{};
    bool regular_written{};
    uint32_t regular_after{};
    bool gate_written{};
    uint32_t gate_after{};
    /// Index into occupied_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OccupiedCellCase occupied_cell_cases[] = {
    {"blocked", {occupied_cell_units, 0}, -262144, 12345, -2097152, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, -1, false, 0, false, 0, false, 0, 0, 1},
    {"clear", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 1, 3, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 0u, 0u, 5, false, 0, false, 0, false, 0, 1, 1},
    {"stopped", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {-1, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 0, false, 0, false, 0, false, 0, 2, 1},
    {"not live", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {-1, 0}, 32u, {occupied_cell_seat, 0}, 0u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 7, false, 0, false, 0, false, 0, 3, 1},
    {"too slow", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 299, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 2, false, 0, false, 0, false, 0, 4, 1},
    {"at pace", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 7, false, 0, false, 0, false, 0, 5, 1},
    {"faster", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 301, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 2, false, 0, false, 0, false, 0, 6, 1},
    {"quarter", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 16384u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 7, false, 0, false, 0, false, 0, 7, 1},
    {"turn", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 16385u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 2, false, 0, false, 0, false, 0, 8, 1},
    {"across zero", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 65535u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 0u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 2, false, 0, false, 0, false, 0, 9, 1},
    {"empty slot", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 0u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 7, false, 0, false, 0, false, 0, 10, 1},
    {"invalid slot", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 2u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 0u, 7, false, 0, false, 0, false, 0, 11, 1},
    {"gate", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 0u, 1u, 4, false, 0, false, 0, false, 0, 12, 2},
    {"peers", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_peer, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 0u, 1u, 0, false, 0, false, 0, false, 0, 14, 2},
    {"no gate table", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {-1, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 0u, 1u, 0, false, 0, false, 0, false, 0, 16, 1},
    {"closed gate", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 0u, 1u, 0, false, 0, false, 0, false, 0, 17, 2},
    {"both", {occupied_cell_units, 0}, 3407872, 12345, 2621440, {occupied_cell_units, 0}, {occupied_cell_units, 312}, 4u, {occupied_cell_motion, 0}, 2, 1, 0u, {occupied_cell_defn, 0}, {occupied_cell_seat, 0}, 400, 16777217u, {occupied_cell_other, 0}, 32u, {occupied_cell_seat, 0}, 16777216u, 200, 0u, 300, {occupied_cell_orders, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, {occupied_cell_node, 0}, 1u, 1u, {occupied_cell_end, 0}, {occupied_cell_nil, 0}, 1u, 1u, {occupied_cell_game, 0}, {occupied_cell_end, 0}, {occupied_cell_end, 0}, 1u, 1u, 4, false, 0, false, 0, false, 0, 19, 2},
};
enum OccupiedCellCalled : uint8_t { occupied_cell_calls_grade, occupied_cell_calls_activate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OccupiedCellCall {
    OccupiedCellCalled called{};
    uint8_t argument_count{};
    OccupiedCellRef arguments[5]{};
    OccupiedCellRef result{};
};
inline constexpr OccupiedCellCall occupied_cell_calls[] = {
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4294901764}, {-1, 4294901759}, {-1, 1}, {-3, 0}}, {-1, 4294967295}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 65539}, {-1, 1}, {-3, 0}}, {-1, 5}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_activate, 1, {{occupied_cell_orders, 0}}, {-1, 1}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_activate, 1, {{occupied_cell_orders, 0}}, {-1, 1}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_activate, 1, {{occupied_cell_orders, 0}}, {-1, 0}},
    {occupied_cell_calls_grade, 5, {{occupied_cell_defn, 0}, {-1, 4}, {-1, 131074}, {-1, 1}, {-3, 0}}, {-1, 7}},
    {occupied_cell_calls_activate, 1, {{occupied_cell_orders, 0}}, {-1, 1}},
};
// End of reference cases vkmwwtmmxs.

// Reference cases, generated: set zhhtwvgzxq, 22 cases. Do not edit by hand.
enum CheckRouteBuffer : int8_t { check_route_game, check_route_system, check_route_main, check_route_motion, check_route_unit, check_route_defn, check_route_seat, check_route_grid, check_route_nav, check_route_vt };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckRouteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CheckRouteCase {
    const char* name{};
    CheckRouteRef self{};
    CheckRouteRef actor{};
    uint8_t game_seat{};
    CheckRouteRef game_grid{};
    uint32_t game_tick{};
    CheckRouteRef system_main{};
    uint8_t main_disabled{};
    CheckRouteRef motion_nav{};
    uint32_t motion_due{};
    uint16_t motion_flags{};
    CheckRouteRef unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_width{};
    uint16_t unit_heading{};
    CheckRouteRef unit_definition{};
    CheckRouteRef unit_seat{};
    int32_t defn_water{};
    int32_t defn_road{};
    uint16_t defn_rate{};
    int16_t defn_depth{};
    int16_t defn_sight{};
    uint8_t defn_interval{};
    uint32_t defn_traits{};
    uint32_t seat_pitch{};
    uint32_t seat_rows{};
    uint16_t grid_visible{};
    CheckRouteRef nav_methods{};
    CheckRouteRef nav_unit{};
    int16_t nav_coords[6]{};
    int32_t nav_count{};
    uint8_t nav_flags{};
    CheckRouteRef match{};
    CheckRouteRef options{};
    /// Index into check_route_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_route_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CheckRouteCase check_route_cases[] = {
    {"disabled", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 1u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, 0, 2, 0u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 0, 6, 0, 0},
    {"flyer", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, 0, 2, 0u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 2048u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 6, 6, 0, 0},
    {"blocked", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, 0, 2, 0u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 12, 6, 0, 1},
    {"last neighbour", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 4357u, {check_route_motion, 0}, 0, 0, 0, 2, 0u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 18, 6, 1, 8},
    {"unchanged pair", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 4294967293u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, 0, 2, 0u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 24, 6, 9, 8},
    {"near", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, 0, 2, 0u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 31, 0, 96, 0}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 30, 10, 17, 16},
    {"far", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, 0, 2, 0u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 144, 0, 192, 0}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 40, 6, 33, 8},
    {"route 0", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 0u, {check_route_motion, 0}, 0, 0, 0, 2, 0u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 1000u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 48, 0, 96, 0}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 46, 8, 41, 16},
    {"route 1", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 2048u, {check_route_motion, 0}, 0, 0, 0, 2, 7001u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 1, 64, 77, -1, 3}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 54, 4, 57, 8},
    {"route 2", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 4096u, {check_route_motion, 0}, 0, 0, 0, 2, 14002u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 999u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, -8, 32, 0, 4, -3}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 58, 12, 65, 16},
    {"route 3", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 6144u, {check_route_motion, 0}, 0, 0, 0, 2, 21003u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 1120u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {3, 99, 0, 85, 73, 12}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 70, 4, 81, 8},
    {"route 4", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 0u, {check_route_motion, 0}, 0, 0, 0, 2, 28004u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 100u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {12, 12, 143, 1, 2, 78}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 74, 4, 89, 8},
    {"route 5", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 2048u, {check_route_motion, 0}, 0, 0, 0, 2, 35005u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 800u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {-20, -1, 10, 44, 51, 0}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 78, 4, 97, 8},
    {"route 6", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 4096u, {check_route_motion, 0}, 0, 0, 0, 2, 42006u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 1234u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 45, 64, 85, 64}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 82, 4, 105, 8},
    {"route 7", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 6144u, {check_route_motion, 0}, 0, 0, 0, 2, 49007u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 765u, 4, 32, 7u, 0u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {20, 30, 90, -95, -4, -5}, 3, 1u, {check_route_game, 0}, {check_route_system, 0}, 86, 12, 113, 16},
    {"water 0", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, -524288, 2, 32768u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 98, 6, 129, 2},
    {"water 1", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, -524288, 2, 32768u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 104, 6, 131, 2},
    {"water 2", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, -524288, 2, 32768u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 110, 6, 133, 9},
    {"water 3", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, -524288, 2, 32768u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 116, 6, 142, 9},
    {"water 4", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, -524288, 2, 32768u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 2u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 122, 6, 151, 10},
    {"shoal", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 0, 0, 0, 2, 0u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 0, 32, 7u, 524288u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 128, 6, 161, 8},
    {"visible edge", {check_route_motion, 0}, {check_route_unit, 0}, 1u, {check_route_grid, 0}, 901u, {check_route_main, 0}, 0u, {check_route_nav, 0}, 305419896u, 65535u, {check_route_motion, 0}, 12582912, 0, 12582912, 2, 12345u, {check_route_defn, 0}, {check_route_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {check_route_vt, 0}, {check_route_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, 1u, {check_route_game, 0}, {check_route_system, 0}, 134, 6, 169, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CheckRouteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CheckRouteChange check_route_changes[] = {
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xf8},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xf8},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x3f},
    {check_route_motion, 55, 0xf8},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x25},
    {check_route_motion, 55, 0x10},
    {check_route_motion, 48, 0x04},
    {check_route_motion, 49, 0x00},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xf8},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xf8},
    {check_route_nav, 12, 0x1f},
    {check_route_nav, 16, 0x60},
    {check_route_nav, 268, 0x02},
    {check_route_nav, 276, 0x09},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xf8},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_nav, 12, 0x30},
    {check_route_nav, 16, 0x60},
    {check_route_nav, 268, 0x02},
    {check_route_nav, 276, 0x09},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_nav, 12, 0x20},
    {check_route_nav, 14, 0x00},
    {check_route_nav, 15, 0x00},
    {check_route_nav, 16, 0x04},
    {check_route_nav, 18, 0xfd},
    {check_route_nav, 19, 0xff},
    {check_route_nav, 268, 0x02},
    {check_route_nav, 276, 0x09},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_nav, 12, 0x5a},
    {check_route_nav, 14, 0xa1},
    {check_route_nav, 15, 0xff},
    {check_route_nav, 16, 0xfc},
    {check_route_nav, 17, 0xff},
    {check_route_nav, 18, 0xfb},
    {check_route_nav, 268, 0x02},
    {check_route_nav, 276, 0x09},
    {check_route_motion, 48, 0x9a},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x3f},
    {check_route_motion, 55, 0xfa},
    {check_route_motion, 48, 0x9a},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x3f},
    {check_route_motion, 55, 0xfa},
    {check_route_motion, 48, 0x93},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xf9},
    {check_route_motion, 48, 0x93},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xf9},
    {check_route_motion, 48, 0x9a},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xfa},
    {check_route_motion, 48, 0x8c},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xf8},
    {check_route_motion, 48, 0x93},
    {check_route_motion, 49, 0x03},
    {check_route_motion, 50, 0x00},
    {check_route_motion, 51, 0x00},
    {check_route_motion, 54, 0x1f},
    {check_route_motion, 55, 0xf9},
};
enum CheckRouteCalled : uint8_t { check_route_calls_probe };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckRouteCall {
    CheckRouteCalled called{};
    uint8_t argument_count{};
    CheckRouteRef arguments[4]{};
    CheckRouteRef result{};
};
inline constexpr CheckRouteCall check_route_calls[] = {
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 4294967295}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 3}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 0}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 0}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 3}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 3}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 4}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 4}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4294443008}}, {-1, 4}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 524288}}, {-1, 4}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293394432}}, {-1, 4}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 4}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293394432}}, {-1, 4}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4294443008}}, {-1, 4}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 524288}}, {-1, 4}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4294443008}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4294443008}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 5}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1572864}}, {-1, 3}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4294443008}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4294443008}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 11614208}, {-1, 0}, {-1, 12181632}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 11534336}, {-1, 0}, {-1, 11534336}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 11534336}, {-1, 0}, {-1, 12582912}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 11534336}, {-1, 0}, {-1, 13631488}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 12582912}, {-1, 0}, {-1, 11534336}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 12582912}, {-1, 0}, {-1, 13631488}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 13631488}, {-1, 0}, {-1, 11534336}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 13631488}, {-1, 0}, {-1, 12582912}}, {-1, 7}},
    {check_route_calls_probe, 4, {{check_route_unit, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 7}},
};
// End of reference cases zhhtwvgzxq.

// clang-format on

namespace movement = oa::kingdoms::sim::movement;

struct GradeCalls {
    const OccupiedCellCase& row;
    uint32_t next{};

    const OccupiedCellCall& take(OccupiedCellCalled which) {
        OA_CHECK(next < row.first_call + row.call_count);
        const auto& call = occupied_cell_calls[next++];
        OA_CHECK(call.called == which);
        return call;
    }
};

void check_occupants() {
    for (const auto& row : occupied_cell_cases) {
        KingdomsUnit units[2]{};
        auto& unit = units[0];
        unit.motion = 1;
        unit.slot_index = row.units_slot;
        unit.footprint_x = row.units_width;
        unit.footprint_z = row.units_height;
        unit.heading = row.units_heading;
        unit.flags = row.units_flags;
        unit.speed_limit = row.units_limit;
        unit.seat = 1;
        units[1].seat = row.units_other_seat.buffer == occupied_cell_peer ? 2 : 1;
        units[1].motion = row.units_other_motion.buffer == occupied_cell_other ? 2 : 0;
        units[1].flags = row.units_other_flags;
        units[1].heading = row.units_other_heading;
        Motion motions[2]{};
        motions[0].speed = row.motion_speed;
        motions[0].flags = row.motion_terrain;
        motions[1].speed = row.other_speed;
        KingdomsPlayer seat{};
        seat.squad_group = row.seat_table.buffer == occupied_cell_orders ? 1 : 0;
        GroundHooks ground{};
        ground.scaled_speed_limit = [](void*, KingdomsUnit* mover, int32_t* out) {
            *out = mover->speed_limit;
            return out;
        };
        GradeCalls calls{row, row.first_call};
        movement::GroundProbe probe{&calls, units, motions, &ground};
        probe.grade = [](void* context, const KingdomsUnit& mover, int32_t packed, int32_t mode) {
            auto& events = *static_cast<GradeCalls*>(context);
            const auto& call = events.take(occupied_cell_calls_grade);
            OA_CHECK(call.arguments[0].buffer == occupied_cell_defn);
            OA_CHECK(static_cast<uint16_t>(call.arguments[1].offset) == mover.slot_index);
            OA_CHECK(static_cast<int32_t>(call.arguments[2].offset) == packed);
            OA_CHECK(call.arguments[3].offset == mode);
            const auto& data = events.row;
            return movement::RouteOccupants{
                static_cast<int32_t>(call.result.offset),
                {&data.node_slot, data.regular},
                {&data.node_slot, data.gate}
            };
        };
        probe.can_open = [](void* context, uint32_t group) {
            OA_CHECK(group == 1);
            const auto& call =
                static_cast<GradeCalls*>(context)->take(occupied_cell_calls_activate);
            OA_CHECK(call.arguments[0].buffer == occupied_cell_orders);
            return static_cast<uint8_t>(call.result.offset);
        };
        OA_CHECK(
            movement_probe_occupied_cell(unit, seat, {row.x, row.y, row.z}, probe) == row.result
        );
        OA_CHECK(calls.next == row.first_call + row.call_count);
    }
}

// clang-format off
// Reference cases, generated: set rrxrkznxjv, 22 cases. Do not edit by hand.
enum RemoteSurveyBuffer : int8_t { remote_survey_game, remote_survey_system, remote_survey_main, remote_survey_motion, remote_survey_unit, remote_survey_defn, remote_survey_seat, remote_survey_grid, remote_survey_nav };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemoteSurveyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RemoteSurveyCase {
    const char* name{};
    RemoteSurveyRef self{};
    RemoteSurveyRef actor{};
    uint8_t game_seat{};
    RemoteSurveyRef game_grid{};
    uint32_t game_tick{};
    RemoteSurveyRef system_main{};
    uint8_t main_disabled{};
    RemoteSurveyRef motion_nav{};
    uint32_t motion_due{};
    uint16_t motion_flags{};
    RemoteSurveyRef unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_width{};
    uint16_t unit_heading{};
    RemoteSurveyRef unit_definition{};
    RemoteSurveyRef unit_seat{};
    int32_t defn_water{};
    int32_t defn_road{};
    uint16_t defn_rate{};
    int16_t defn_depth{};
    int16_t defn_sight{};
    uint8_t defn_interval{};
    uint32_t defn_traits{};
    uint32_t seat_pitch{};
    uint32_t seat_rows{};
    uint16_t grid_visible{};
    RemoteSurveyRef nav_methods{};
    RemoteSurveyRef nav_unit{};
    int16_t nav_coords[6]{};
    int32_t nav_count{};
    RemoteSurveyRef match{};
    RemoteSurveyRef options{};
    /// Index into remote_survey_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remote_survey_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RemoteSurveyCase remote_survey_cases[] = {
    {"disabled", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 1u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, 0, 2, 0u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 0, 6, 0, 0},
    {"flyer", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, 0, 2, 0u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 2048u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 6, 6, 0, 0},
    {"blocked", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, 0, 2, 0u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 12, 6, 0, 1},
    {"last neighbour", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 4357u, {remote_survey_motion, 0}, 0, 0, 0, 2, 0u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 18, 6, 1, 8},
    {"unchanged pair", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 4294967293u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, 0, 2, 0u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 24, 6, 9, 8},
    {"near", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, 0, 2, 0u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 31, 0, 96, 0}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 30, 9, 17, 16},
    {"far", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, 0, 2, 0u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 144, 0, 192, 0}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 39, 6, 33, 8},
    {"route 0", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 0u, {remote_survey_motion, 0}, 0, 0, 0, 2, 0u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 1000u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 48, 0, 96, 0}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 45, 7, 41, 16},
    {"route 1", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 2048u, {remote_survey_motion, 0}, 0, 0, 0, 2, 7001u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 1, 64, 77, -1, 3}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 52, 4, 57, 8},
    {"route 2", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 4096u, {remote_survey_motion, 0}, 0, 0, 0, 2, 14002u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 999u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, -8, 32, 0, 4, -3}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 56, 11, 65, 16},
    {"route 3", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 6144u, {remote_survey_motion, 0}, 0, 0, 0, 2, 21003u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 1120u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {3, 99, 0, 85, 73, 12}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 67, 4, 81, 8},
    {"route 4", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 0u, {remote_survey_motion, 0}, 0, 0, 0, 2, 28004u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 100u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {12, 12, 143, 1, 2, 78}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 71, 4, 89, 8},
    {"route 5", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 2048u, {remote_survey_motion, 0}, 0, 0, 0, 2, 35005u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 800u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {-20, -1, 10, 44, 51, 0}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 75, 4, 97, 8},
    {"route 6", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 4096u, {remote_survey_motion, 0}, 0, 0, 0, 2, 42006u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 1234u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 45, 64, 85, 64}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 79, 4, 105, 8},
    {"route 7", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 6144u, {remote_survey_motion, 0}, 0, 0, 0, 2, 49007u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 765u, 4, 32, 7u, 0u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {20, 30, 90, -95, -4, -5}, 3, {remote_survey_game, 0}, {remote_survey_system, 0}, 83, 11, 113, 16},
    {"water 0", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, -524288, 2, 32768u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 94, 6, 129, 2},
    {"water 1", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, -524288, 2, 32768u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 100, 6, 131, 2},
    {"water 2", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, -524288, 2, 32768u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 106, 6, 133, 9},
    {"water 3", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, -524288, 2, 32768u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 112, 6, 142, 9},
    {"water 4", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, -524288, 2, 32768u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 2u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 118, 6, 151, 10},
    {"shoal", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 0, 0, 0, 2, 0u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 0, 32, 7u, 524288u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 124, 6, 161, 8},
    {"visible edge", {remote_survey_motion, 0}, {remote_survey_unit, 0}, 1u, {remote_survey_grid, 0}, 901u, {remote_survey_main, 0}, 0u, {remote_survey_nav, 0}, 305419896u, 65535u, {remote_survey_motion, 0}, 12582912, 0, 12582912, 2, 12345u, {remote_survey_defn, 0}, {remote_survey_seat, 0}, 32768, 98304, 500u, 4, 32, 7u, 524288u, 16u, 16u, 0u, {-1, 14536720}, {remote_survey_unit, 0}, {0, 0, 0, 32, 0, 32}, 2, {remote_survey_game, 0}, {remote_survey_system, 0}, 130, 6, 169, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemoteSurveyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RemoteSurveyChange remote_survey_changes[] = {
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xf8},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xf8},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x3f},
    {remote_survey_motion, 55, 0xf8},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x25},
    {remote_survey_motion, 55, 0x10},
    {remote_survey_motion, 48, 0x04},
    {remote_survey_motion, 49, 0x00},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xf8},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xf8},
    {remote_survey_nav, 12, 0x1f},
    {remote_survey_nav, 16, 0x60},
    {remote_survey_nav, 24, 0x02},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xf8},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_nav, 12, 0x30},
    {remote_survey_nav, 16, 0x60},
    {remote_survey_nav, 24, 0x02},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_nav, 12, 0x20},
    {remote_survey_nav, 14, 0x00},
    {remote_survey_nav, 15, 0x00},
    {remote_survey_nav, 16, 0x04},
    {remote_survey_nav, 18, 0xfd},
    {remote_survey_nav, 19, 0xff},
    {remote_survey_nav, 24, 0x02},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_nav, 12, 0x5a},
    {remote_survey_nav, 14, 0xa1},
    {remote_survey_nav, 15, 0xff},
    {remote_survey_nav, 16, 0xfc},
    {remote_survey_nav, 17, 0xff},
    {remote_survey_nav, 18, 0xfb},
    {remote_survey_nav, 24, 0x02},
    {remote_survey_motion, 48, 0x9a},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x3f},
    {remote_survey_motion, 55, 0xfa},
    {remote_survey_motion, 48, 0x9a},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x3f},
    {remote_survey_motion, 55, 0xfa},
    {remote_survey_motion, 48, 0x93},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xf9},
    {remote_survey_motion, 48, 0x93},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xf9},
    {remote_survey_motion, 48, 0x9a},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xfa},
    {remote_survey_motion, 48, 0x8c},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xf8},
    {remote_survey_motion, 48, 0x93},
    {remote_survey_motion, 49, 0x03},
    {remote_survey_motion, 50, 0x00},
    {remote_survey_motion, 51, 0x00},
    {remote_survey_motion, 54, 0x1f},
    {remote_survey_motion, 55, 0xf9},
};
enum RemoteSurveyCalled : uint8_t { remote_survey_calls_probe };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RemoteSurveyCall {
    RemoteSurveyCalled called{};
    uint8_t argument_count{};
    RemoteSurveyRef arguments[4]{};
    RemoteSurveyRef result{};
};
inline constexpr RemoteSurveyCall remote_survey_calls[] = {
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 4294967295}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 3}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 0}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 0}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 3}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 3}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 4}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 4}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4294443008}}, {-1, 4}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 524288}}, {-1, 4}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293394432}}, {-1, 4}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 4}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293394432}}, {-1, 4}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4294443008}}, {-1, 4}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 524288}}, {-1, 4}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4294443008}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4294443008}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 5}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1572864}}, {-1, 3}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4294443008}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293394432}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4294443008}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 524288}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 4293918720}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 4293918720}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 0}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 1048576}, {-1, 0}, {-1, 1048576}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 11614208}, {-1, 0}, {-1, 12181632}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 11534336}, {-1, 0}, {-1, 11534336}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 11534336}, {-1, 0}, {-1, 12582912}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 11534336}, {-1, 0}, {-1, 13631488}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 12582912}, {-1, 0}, {-1, 11534336}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 12582912}, {-1, 0}, {-1, 13631488}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 13631488}, {-1, 0}, {-1, 11534336}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 13631488}, {-1, 0}, {-1, 12582912}}, {-1, 7}},
    {remote_survey_calls_probe, 4, {{remote_survey_unit, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 7}},
};
// End of reference cases rrxrkznxjv.
// clang-format on

template <
    class Path,
    auto& Rows,
    auto& Changes,
    auto& Events,
    auto UnitBuffer,
    auto MotionBuffer,
    auto NavBuffer>
void check_routes() {
    for (const auto& row : Rows) {
        KingdomsGame game{};
        game.periodic_seat = row.game_seat;
        game.sim_tick = row.game_tick;
        KingdomsPlayer seat{};
        seat.los_pitch = row.seat_pitch;
        seat.los_rows = row.seat_rows;
        uint16_t sight[256]{row.grid_visible};
        KingdomsUnit unit{};
        unit.motion = 1;
        unit.pos_x = row.unit_x;
        unit.pos_y = row.unit_y;
        unit.pos_z = row.unit_z;
        unit.footprint_x = row.unit_width;
        unit.heading = row.unit_heading;
        KingdomsUnitDef def{};
        def.water_multiplier = row.defn_water;
        def.road_multiplier = row.defn_road;
        def.turn_rate = row.defn_rate;
        def.min_water_depth = row.defn_depth;
        def.sight_distance = row.defn_sight;
        def.speed_byte = row.defn_interval;
        def.trait_flags = row.defn_traits;
        Motion motion{};
        motion.navigator = 1;
        motion.due = row.motion_due;
        motion.flags = row.motion_flags;
        Path nav{};
        if constexpr (std::is_same_v<Path, movement::RemotePath>) {
            nav.count = row.nav_count;
            for (size_t i = 0; i < std::size(nav.points); ++i)
                nav.points[i] = {row.nav_coords[i * 2], row.nav_coords[i * 2 + 1]};
        } else {
            nav.point_count = row.nav_count;
            nav.flags = row.nav_flags;
            std::memcpy(
                reinterpret_cast<uint8_t*>(&nav) + offsetof(movement::Navigator, anchor_x),
                row.nav_coords,
                sizeof row.nav_coords
            );
        }
        auto expected_motion = motion;
        auto expected_nav = nav;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& delta = Changes[row.first_change + i];
            OA_CHECK(delta.buffer == MotionBuffer || delta.buffer == NavBuffer);
            auto* bytes = delta.buffer == MotionBuffer
                              ? reinterpret_cast<uint8_t*>(&expected_motion)
                              : reinterpret_cast<uint8_t*>(&expected_nav);
            bytes[delta.offset] = delta.value;
        }

        struct Probes {
            uint32_t next, end;
            KingdomsUnit* unit;
        };

        Probes calls{row.first_call, row.first_call + row.call_count, &unit};
        movement::RouteSurvey survey{&calls, row.main_disabled, sight};
        survey.probe = [](void* context,
                          KingdomsUnit& mover,
                          const KingdomsPlayer&,
                          const movement::WorldPoint& point) -> int32_t {
            auto& calls = *static_cast<Probes*>(context);
            OA_CHECK(calls.next < calls.end);
            if (calls.next >= calls.end)
                return -1;
            const auto& event = Events[calls.next++];
            OA_CHECK(&mover == calls.unit);
            OA_CHECK(event.arguments[0].buffer == UnitBuffer);
            OA_CHECK(static_cast<int32_t>(event.arguments[1].offset) == point.x);
            OA_CHECK(static_cast<int32_t>(event.arguments[2].offset) == point.y);
            OA_CHECK(static_cast<int32_t>(event.arguments[3].offset) == point.z);
            return static_cast<int32_t>(event.result.offset);
        };
        movement_step_around_cells(motion, unit, def, seat, game, &nav, survey);
        OA_CHECK(calls.next == calls.end);
        OA_CHECK(std::memcmp(&motion, &expected_motion, sizeof motion) == 0);
        OA_CHECK(std::memcmp(&nav, &expected_nav, sizeof nav) == 0);
    }
}

} // namespace

int main() {
    check_occupants();
    check_routes<
        movement::Navigator,
        check_route_cases,
        check_route_changes,
        check_route_calls,
        check_route_unit,
        check_route_motion,
        check_route_nav>();
    check_routes<
        movement::RemotePath,
        remote_survey_cases,
        remote_survey_changes,
        remote_survey_calls,
        remote_survey_unit,
        remote_survey_motion,
        remote_survey_nav>();
    check_segment_offsets();
    check_shared_names();
    check_speed_cases();
    check_recorded_flights();
    check_recorded_speeds();
    check_recorded_steers();
    check_flight_cases();
    check_steer_cases();
    check_steer_binds();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
