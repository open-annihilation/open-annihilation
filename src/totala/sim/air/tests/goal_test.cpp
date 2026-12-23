// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The air driver's unit, weapon and heading choices for shared flying goals.
#include "air_fixture.hpp"
#include "oa/test/check.hpp"

namespace {
using namespace air_test;

void tracking() {
    Fixture f;
    auto& flyer = f.unit(1);
    auto& target = f.unit(2);
    flyer.position = {69, -800, 422};
    flyer.weapons[0].def = 1;
    f.state->game.weapon_defs[0].range = 345;
    uint32_t events{};
    auto goal = air_goal_follow_unit(f.host, &events, &flyer, &target);
    OA_CHECK(goal.flags == 7 && goal.query_point == -1);
    OA_CHECK(goal.order_events == &events && goal.unit == &flyer && goal.target == &target);
    OA_CHECK(goal.point.x == 69 && goal.point.y == -800 && goal.point.z == 422);
    OA_CHECK(goal.stand_off == 22609920);
    target.def = oa_ref_from_index(1);
    target.heading = 3456;
    goal = air_goal_follow_unit(f.host, &events, &flyer, &target);
    OA_CHECK(goal.flags == 1 && goal.stand_off == 0);
    uint16_t heading = 234;
    OA_CHECK(!air_goal_heading(&goal, &heading) && heading == 234);
    air_goal_set_altitude(&goal, f.host, 12);
    OA_CHECK(goal.point.y == -800 && goal.flags == 9);
    goal = air_goal_over_unit(&events, &flyer, &target, -1);
    OA_CHECK(goal.flags == 5 && air_goal_heading(&goal, &heading) && heading == 3456);
    target.def = 0;
    goal = air_goal_follow_unit(f.host, &events, &flyer, &target);
    OA_CHECK(goal.flags == 1);
    target.def = oa_ref_from_index(0);
    goal = air_goal_follow_unit(f.host, &events, nullptr, &target);
    OA_CHECK(goal.flags == 7 && goal.stand_off == 6553600);
    goal = air_goal_facing_unit(&events, &flyer, &target, {});
    OA_CHECK(goal.flags == 163);
    goal = air_goal_at_point(&events, &flyer, {65536, 77, 196608});
    f.host.terrain_height = [](void*, oa_fixed x, oa_fixed z) {
        OA_CHECK(x == 65536 && z == 196608);
        return 22;
    };
    air_goal_set_altitude(&goal, f.host, 12);
    OA_CHECK(goal.point.y == 2228224 && goal.altitude == 12 && goal.flags == 40);
    air_goal_set_bearing(&goal, 51948);
    air_goal_set_arrival_radius(&goal, -721);
    OA_CHECK(goal.bearing == 51948 && goal.arrival_radius == -721 && goal.flags == 120);
}

void sliding() {
    Fixture f;
    auto& flyer = f.unit(1);
    flyer.position = {0, 0, 3145728};
    auto goal = air_goal_seek(nullptr, &flyer, {}, {0, 19, -65536});
    OA_CHECK(!air_goal_arrived(&goal, f.host, &flyer));
    goal.flags = 1;
    OA_CHECK(air_goal_arrived(&goal, f.host, &flyer));
    goal.heading = 12345;
    OA_CHECK(!air_goal_arrived(&goal, f.host, &flyer));
    f.state->unit_defs[0].turn_rate = 8192;
    FixedVec3 out{};
    OA_CHECK(air_goal_position(&goal, f.host, &out));
    OA_CHECK(goal.point.z == -65536 && goal.step.y == 0);
    OA_CHECK(goal.step.x == -6424 && goal.step.z == -65220);
    flyer.position = {0, 0, 0};
    uint16_t heading = 123;
    OA_CHECK(air_goal_heading(&goal, &heading) && heading == 0);
    goal.unit = nullptr;
    heading = 123;
    OA_CHECK(air_goal_heading(&goal, &heading) && heading == 0);
    OA_CHECK(air_goal_position(&goal, f.host, &out));
    OA_CHECK(goal.step.x == -6424 && goal.step.z == -65220);
}
} // namespace

int main() {
    tracking();
    sliding();
    return oa::test::check_exit_status();
}
