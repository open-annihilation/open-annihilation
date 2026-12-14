// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Exercise a reordered record with a short unit token and a different stride.
#include "oa/sim/air_goal_shared.hpp"
#include "oa/test/check.hpp"

namespace {
namespace goals = oa::sim::air_goal_shared;

struct Point {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

struct Goal {
    Point step{};
    int32_t stand_off{};
    uint16_t heading{};
    uint16_t unit{};
    int16_t altitude{};
    int16_t arrival_radius{};
    Point point{};
    int16_t query_point{};
    uint16_t bearing{};
    uint16_t flags{};
};

void test_target() {
    Goal slots[3]{};
    auto& g = slots[1];
    g.arrival_radius = 52;
    g.altitude = 123;
    int reads = 0;
    goals::follow_unit(
        g,
        uint16_t{23},
        [&] { g.point = {69, -800, 422}; },
        [] { return true; },
        [&] {
            ++reads;
            return 345;
        }
    );
    OA_CHECK(g.unit == 23 && g.flags == 7 && g.query_point == -1);
    OA_CHECK(g.arrival_radius == 0 && g.altitude == 0);
    OA_CHECK(g.point.x == 69 && g.point.y == -800 && g.point.z == 422);
    OA_CHECK(g.stand_off == 22609920 && reads == 1);
    g.flags = 32;
    goals::set_altitude(g, 12, [] { return 22; }, [&](int32_t y) { g.point.y = y; });
    OA_CHECK(g.flags == 40 && g.point.y == 2228224 && g.altitude == 12);
    g.flags = 35075;
    goals::set_bearing(g, 51948);
    OA_CHECK(g.bearing == 51948 && g.flags == 35139);
    g.flags = 35075;
    goals::set_arrival_radius(g, -721);
    OA_CHECK(g.arrival_radius == -721 && g.flags == 35091);
    OA_CHECK(slots[0].flags == 0 && slots[2].step.x == 0);
}

void test_seek() {
    Goal g{};
    g.flags = 11;
    goals::seek(g, uint16_t{17}, Point{111, 222, 333}, Point{-123, 456, 98765});
    OA_CHECK(g.flags == 0 && g.unit == 17);
    OA_CHECK(g.point.x == 111 && g.point.y == 222 && g.point.z == 333);
    OA_CHECK(g.step.x == -123 && g.step.y == 456 && g.step.z == 98765);
    Point out{};
    auto direction = [](Point, Point) { return 0; };
    g.point = {2147483640, 35, -2147483640};
    g.step = {0, 19, -65536};
    g.flags = 1;
    g.heading = 0;
    goals::advance(g, out, direction, [] { return 1024; });
    OA_CHECK(out.x == 2147483640 && out.y == 35 && out.z == -2147483640);
    OA_CHECK(g.point.z == 2147418120 && g.step.y == 19);
    g.point = {2, 44, 12};
    g.heading = 4444;
    OA_CHECK(goals::seek_heading(g, Point{30, 8, 17}, direction, uint16_t{2121}) == 4444);
    g.point = {};
    const auto length = [](int32_t x, int32_t z) {
        return oa::base::game_math::planar_length(x, z);
    };
    OA_CHECK(!goals::near(g, Point{3145728, 0, 0}, length));
    OA_CHECK(goals::near(g, Point{0, 0, 3145727}, length));
}
} // namespace

int main() {
    test_target();
    test_seek();
    return oa::test::check_exit_status();
}
