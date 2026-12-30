// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Flight start, pitched speed and steering.
// Expected values are literals.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <cstring>

#include <cstdio>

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
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/movement/tests/cases/ground_test.txt"};

enum BeginFlightBuffer : int8_t { begin_flight_unit, begin_flight_motion };

struct BeginFlightCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    int32_t kept_second{};
    int32_t kept_third{};
    int32_t suppress{};
    oa::test::Ref unit_motion{};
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

enum BeginFlightCalled : uint8_t { begin_flight_calls_clear_weapon_busy, begin_flight_calls_send_carry_link, begin_flight_calls_toggle_activity, begin_flight_calls_play_and_post, begin_flight_calls_post_script_event };
using BeginFlightCall = oa::test::Call<BeginFlightCalled, 5>;

inline const auto& begin_flight_cases = reference_file.cases<BeginFlightCase, 5>("begin_flight");
inline const auto& begin_flight_changes = reference_file.changes<1>("begin_flight");
inline const auto& begin_flight_calls = reference_file.calls<BeginFlightCalled, 5, 14>("begin_flight");

// clang-format on

// clang-format off
enum LimitSpeedBuffer : int8_t { limit_speed_motion, limit_speed_unit_motion, limit_speed_unit, limit_speed_definition, limit_speed_seat, limit_speed_navigator, limit_speed_unit_navigator, limit_speed_methods, limit_speed_answers };

struct LimitSpeedCase {
    const char* name{};
    oa::test::Ref motion_arg{};
    oa::test::Ref unit_arg{};
    int32_t delta{};
    oa::test::Ref motion_navigator{};
    int32_t motion_speed{};
    uint16_t motion_flags{};
    oa::test::Ref unit_motion_navigator{};
    uint16_t unit_motion_flags{};
    oa::test::Ref unit_motion{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_seat{};
    uint32_t unit_squad{};
    int32_t unit_speed_limit{};
    int32_t definition_max_velocity{};
    int32_t definition_water_multiplier{};
    int32_t definition_road_multiplier{};
    int16_t definition_min_water_depth{};
    uint32_t definition_trait_flags{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    oa::test::Ref navigator_methods{};
    oa::test::Ref unit_navigator_methods{};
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

enum LimitSpeedCalled : uint8_t { limit_speed_calls_terrain_enabled, limit_speed_calls_terrain_factor, limit_speed_calls_terrain_present, limit_speed_calls_terrain_ground, limit_speed_calls_terrain_water };
using LimitSpeedCall = oa::test::Call<LimitSpeedCalled, 2>;

inline const auto& limit_speed_cases = reference_file.cases<LimitSpeedCase, 6>("limit_speed");
inline const auto& limit_speed_changes = reference_file.changes<23>("limit_speed");
inline const auto& limit_speed_calls = reference_file.calls<LimitSpeedCalled, 2, 17>("limit_speed");

// clang-format on

// clang-format off
enum SteerTowardGoalBuffer : int8_t { steer_toward_goal_motion, steer_toward_goal_unit, steer_toward_goal_definition, steer_toward_goal_seat, steer_toward_goal_navigator, steer_toward_goal_methods, steer_toward_goal_route, steer_toward_goal_limits };

struct SteerTowardGoalCase {
    const char* name{};
    oa::test::Ref motion_arg{};
    oa::test::Ref unit_arg{};
    oa::test::Ref motion_navigator{};
    int32_t motion_speed{};
    int16_t motion_turn{};
    int16_t motion_started_degrees{};
    int16_t motion_rest_heading{};
    uint16_t motion_flags{};
    oa::test::Ref unit_motion{};
    uint16_t unit_heading{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_seat{};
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
    oa::test::Ref navigator_methods{};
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

enum SteerTowardGoalCalled : uint8_t { steer_toward_goal_calls_goal_present, steer_toward_goal_calls_terrain_enabled, steer_toward_goal_calls_start_named_script, steer_toward_goal_calls_route_points, steer_toward_goal_calls_scaled_speed_limit };
using SteerTowardGoalCall = oa::test::Call<SteerTowardGoalCalled, 9>;

inline const auto& steer_toward_goal_cases = reference_file.cases<SteerTowardGoalCase, 36>("steer_toward_goal");
inline const auto& steer_toward_goal_changes = reference_file.changes<323>("steer_toward_goal");
inline const auto& steer_toward_goal_calls = reference_file.calls<SteerTowardGoalCalled, 9, 281>("steer_toward_goal");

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
            const oa::test::Change& byte = begin_flight_changes[item.first_change + change];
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
            const oa::test::Change& byte = limit_speed_changes[item.first_change + change];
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
            const oa::test::Change& byte = steer_toward_goal_changes[item.first_change + change];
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
    oa::test::expect_not_implemented("movement sight grid", call_short_sight_grid);
    oa::test::expect_not_implemented("carry reference", [] { detach_with_bad_carrier(0, 0); });
    oa::test::expect_not_implemented("carry unit", [] { detach_with_bad_carrier(2, 1); });
    // With no sound the old carrier is never read outside the pool.
    detach_with_bad_carrier(2, 0);
    oa::test::expect_abort("sim_limit_speed_by_pitch: unit.motion\n", call_null_motion);
    oa::test::expect_abort("sim_steer_toward_goal: motion.navigator\n", call_null_navigator);
    oa::test::expect_abort("sim_limit_speed_by_pitch: unit.seat\n", call_null_seat);
    oa::test::expect_not_implemented("goal_present", call_unset_goal);
    oa::test::expect_not_implemented("scaled_speed_limit", call_unset_scaled);
    oa::test::expect_not_implemented("clear_weapon_busy", call_unset_clear);
    oa::test::expect_not_implemented("send_activity", call_unset_send);
    oa::test::expect_abort("sim_begin_flight: unit.motion\n", call_flight_null);
}

// clang-format off
struct SegmentOffsetCase {
    int32_t ax{};
    int32_t az{};
    int32_t bx{};
    int32_t bz{};
    int32_t x{};
    int32_t z{};
    int32_t result{};
};

inline const auto& segment_offset_cases = reference_file.cases<SegmentOffsetCase, 44>("segment_offset");

// clang-format on

void check_segment_offsets() {
    for (const auto& row : segment_offset_cases) {
        const RouteSpan line{{row.ax, 0, row.az}, {row.bx, 0, row.bz}};
        OA_CHECK(movement_segment_offset(line, {row.x, 0, row.z}) == row.result);
    }
}

// clang-format off
enum OccupiedCellBuffer : int8_t { occupied_cell_game, occupied_cell_units, occupied_cell_motion, occupied_cell_other, occupied_cell_seat, occupied_cell_peer, occupied_cell_defn, occupied_cell_orders, occupied_cell_end, occupied_cell_nil, occupied_cell_node };

struct OccupiedCellCase {
    const char* name{};
    oa::test::Ref unit{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    oa::test::Ref game_base{};
    oa::test::Ref game_last{};
    uint16_t units_slot{};
    oa::test::Ref units_motion{};
    int16_t units_width{};
    int16_t units_height{};
    uint16_t units_heading{};
    oa::test::Ref units_definition{};
    oa::test::Ref units_seat{};
    int32_t units_limit{};
    uint32_t units_flags{};
    oa::test::Ref units_other_motion{};
    uint16_t units_other_heading{};
    oa::test::Ref units_other_seat{};
    uint32_t units_other_flags{};
    int32_t motion_speed{};
    uint16_t motion_terrain{};
    int32_t other_speed{};
    oa::test::Ref seat_table{};
    oa::test::Ref end_first{};
    oa::test::Ref end_root{};
    oa::test::Ref end_last{};
    uint8_t end_nil{};
    uint8_t nil_nil{};
    oa::test::Ref node_up{};
    oa::test::Ref node_right{};
    uint16_t node_slot{};
    uint32_t initialized{};
    oa::test::Ref match{};
    oa::test::Ref ordinary{};
    oa::test::Ref gates{};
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

enum OccupiedCellCalled : uint8_t { occupied_cell_calls_grade, occupied_cell_calls_activate };
using OccupiedCellCall = oa::test::Call<OccupiedCellCalled, 5>;

inline const auto& occupied_cell_cases = reference_file.cases<OccupiedCellCase, 17>("occupied_cell");
inline const auto& occupied_cell_calls = reference_file.calls<OccupiedCellCalled, 5, 21>("occupied_cell");

enum CheckRouteBuffer : int8_t { check_route_game, check_route_system, check_route_main, check_route_motion, check_route_unit, check_route_defn, check_route_seat, check_route_grid, check_route_nav, check_route_vt };

struct CheckRouteCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref actor{};
    uint8_t game_seat{};
    oa::test::Ref game_grid{};
    uint32_t game_tick{};
    oa::test::Ref system_main{};
    uint8_t main_disabled{};
    oa::test::Ref motion_nav{};
    uint32_t motion_due{};
    uint16_t motion_flags{};
    oa::test::Ref unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_width{};
    uint16_t unit_heading{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_seat{};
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
    oa::test::Ref nav_methods{};
    oa::test::Ref nav_unit{};
    int16_t nav_coords[6]{};
    int32_t nav_count{};
    uint8_t nav_flags{};
    oa::test::Ref match{};
    oa::test::Ref options{};
    /// Index into check_route_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into check_route_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckRouteCalled : uint8_t { check_route_calls_probe };

inline const auto& check_route_cases = reference_file.cases<CheckRouteCase, 22>("check_route");
inline const auto& check_route_changes = reference_file.changes<140>("check_route");
inline const auto& check_route_calls = reference_file.calls<CheckRouteCalled, 4, 178>("check_route");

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
enum RemoteSurveyBuffer : int8_t { remote_survey_game, remote_survey_system, remote_survey_main, remote_survey_motion, remote_survey_unit, remote_survey_defn, remote_survey_seat, remote_survey_grid, remote_survey_nav };

struct RemoteSurveyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref actor{};
    uint8_t game_seat{};
    oa::test::Ref game_grid{};
    uint32_t game_tick{};
    oa::test::Ref system_main{};
    uint8_t main_disabled{};
    oa::test::Ref motion_nav{};
    uint32_t motion_due{};
    uint16_t motion_flags{};
    oa::test::Ref unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_width{};
    uint16_t unit_heading{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_seat{};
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
    oa::test::Ref nav_methods{};
    oa::test::Ref nav_unit{};
    int16_t nav_coords[6]{};
    int32_t nav_count{};
    oa::test::Ref match{};
    oa::test::Ref options{};
    /// Index into remote_survey_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remote_survey_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RemoteSurveyCalled : uint8_t { remote_survey_calls_probe };

inline const auto& remote_survey_cases = reference_file.cases<RemoteSurveyCase, 22>("remote_survey");
inline const auto& remote_survey_changes = reference_file.changes<136>("remote_survey");
inline const auto& remote_survey_calls = reference_file.calls<RemoteSurveyCalled, 4, 178>("remote_survey");

// clang-format on

template <class Path, auto UnitBuffer, auto MotionBuffer, auto NavBuffer>
void check_routes(const auto& rows, const auto& changes, const auto& events) {
    for (const auto& row : rows) {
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
            const auto& delta = changes[row.first_change + i];
            OA_CHECK(delta.buffer == MotionBuffer || delta.buffer == NavBuffer);
            auto* bytes = delta.buffer == MotionBuffer
                              ? reinterpret_cast<uint8_t*>(&expected_motion)
                              : reinterpret_cast<uint8_t*>(&expected_nav);
            bytes[delta.offset] = delta.value;
        }

        struct Probes {
            decltype(&events[0]) next, end;
            KingdomsUnit* unit;
        };

        Probes calls{events + row.first_call, events + row.first_call + row.call_count, &unit};
        movement::RouteSurvey survey{&calls, row.main_disabled, sight};
        survey.probe = [](void* context,
                          KingdomsUnit& mover,
                          const KingdomsPlayer&,
                          const movement::WorldPoint& point) -> int32_t {
            auto& calls = *static_cast<Probes*>(context);
            OA_CHECK(calls.next < calls.end);
            if (calls.next >= calls.end)
                return -1;
            const auto& event = *calls.next++;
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
    check_routes<movement::Navigator, check_route_unit, check_route_motion, check_route_nav>(
        check_route_cases, check_route_changes, check_route_calls
    );
    check_routes<movement::RemotePath, remote_survey_unit, remote_survey_motion, remote_survey_nav>(
        remote_survey_cases, remote_survey_changes, remote_survey_calls
    );
    check_segment_offsets();
    check_speed_cases();
    check_recorded_flights();
    check_recorded_speeds();
    check_recorded_steers();
    check_flight_cases();
    check_steer_cases();
    check_steer_binds();
    check_ends();
    return oa::test::check_exit_status();
}
