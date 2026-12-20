// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/unit_movement/movement.hpp"
#include "oa/sim/unit_movement/terrain.hpp"
#include "oa/base/game_math.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::cerr << "failed: " #x << "\n";                                                    \
            std::abort();                                                                          \
        }                                                                                          \
    } while (false)
#include <stdexcept>
using namespace oa::sim::unit_movement;

struct Fixture : Host {
    bool allowed = true;
    unsigned calls = 0;

    bool can_occupy(const Unit&, std::array<int16_t, 2>, uint8_t) override {
        calls = calls * 10 + 1;
        return allowed;
    }

    void remove_occupancy(Unit&) override { calls = calls * 10 + 2; }

    void insert_occupancy(Unit&) override { calls = calls * 10 + 3; }

    void update_spatial_membership(Unit&) override { calls = calls * 10 + 4; }
};

/// Turns with the results the game gives for these requests.
void check_turns() {
    struct Case {
        uint16_t heading;
        int16_t request;
        uint16_t limit;
        int16_t turned;
        uint16_t after;
    };

    constexpr Case cases[]{
        {65500, 200, 100, 100, 64},
        {40, -200, 100, -100, 65476},
        {40, -100, 100, -100, 65476},
        {40, 99, 100, 99, 139},
        {10, 0, 100, 0, 10},
        {10, -32768, 40000, -32768, 32778},
        {10, 50, 0, 0, 10},
    };
    for (const Case& item : cases) {
        Unit unit;
        Movement movement;
        movement.turn = 9;
        unit.heading = item.heading;
        unit.type.maximum_turn = item.limit;
        turn(unit, movement, item.request);
        CHECK(movement.turn == item.turned && unit.heading == item.after);
        CHECK(unit.flags == (item.request != 0 ? position_dirty : 0u));
    }
}

/// Paces a unit with the speeds and velocities the game gives.
void check_paces() {
    const auto pace = [](int16_t pitch, Fixed height, uint8_t sea, uint32_t flags) {
        Unit unit;
        Movement movement;
        unit.heading = 0x1234;
        unit.pitch = pitch;
        unit.position = {0x7000000, height, 0x7000000};
        unit.type.maximum_speed = 234567;
        unit.type.flags = flags;
        movement.speed = 300001;
        accelerate(unit, movement, 5, sea);
        return movement;
    };

    struct Slope {
        int16_t pitch;
        Fixed speed;
        Fixed x;
        Fixed z;
    };

    constexpr Slope slopes[]{
        {-32768, 58641, -25076, -53007},
        {-10240, 58641, -25076, -53007},
        {-8192, 129011, -55167, -116617},
        {-6144, 164196, -70212, -148422},
        {-4096, 199381, -85258, -180227},
        {-1, 234567, -100304, -212032},
        {0, 234567, -100304, -212032},
        {2048, 175925, -75228, -159024},
        {4096, 117283, -50152, -106016},
        {6144, 58641, -25076, -53007},
        {8192, 46913, -20061, -42406},
        {10240, 35185, -15046, -31805},
        {32767, 35185, -15046, -31805},
    };
    for (const Slope& item : slopes) {
        const auto movement = pace(item.pitch, 0, 0, 0);
        CHECK(movement.speed == item.speed);
        CHECK((movement.velocity == std::array<Fixed, 3>{item.x, 0, item.z}));
    }
    // The type flags 0x1000 and 0x80000 keep a unit's speed under water.
    CHECK(pace(0, 655359, 10, 0).speed == 117283);
    CHECK(pace(0, 655360, 10, 0).speed == 234567);
    CHECK(pace(0, 589824, 10, 0x80000).speed == 234567);
    CHECK(pace(0, 589824, 10, 0x1000).speed == 234567);
    CHECK(pace(0, 589824, 10, 0x40000).speed == 117283);
    CHECK(pace(0, -65536, 10, 0).speed == 117283);

    CHECK(braking_distance(131072, 8192) == 1048576);
    CHECK(braking_distance(98304, 1) == 4831838208);
    CHECK(braking_distance(123457, -777) == -9807964);
    CHECK(braking_distance(7654321, 321) == 91259548222);
}

int main() {
    check_turns();
    check_paces();
    Unit u;
    Movement m;
    Fixture h;
    CHECK(sine_scaled(0, 65536) == 0);
    CHECK(cosine_scaled(0, 65536) == 65536);
    u.type.maximum_turn = 100;
    u.heading = 65500;
    turn(u, m, 200);
    CHECK(u.heading == 64 && m.turn == 100 && u.flags == position_dirty);
    u.flags = 0;
    turn(u, m, 0);
    CHECK(u.flags == 0 && m.turn == 0);
    u.type.maximum_speed = 65536;
    u.heading = 0;
    accelerate(u, m, 131072, 0);
    CHECK(m.speed == 65536 && m.velocity[2] == -65536);
    accelerate(u, m, 0, 1);
    CHECK(m.speed == 32768);
    CHECK(braking_distance(65536, 32768) == 65536);
    CHECK(!braking_distance(1, 0));
    u = {};
    m = {};
    u.type.maximum_speed = 65536;
    u.footprint = {1, 1};
    u.position = {524288, 0, 524288};
    m.velocity = {65536, 0, 0};
    integrate_unattached(u, m, 7, true, h);
    CHECK(u.position[0] == 589824 && m.last_motion_tick == 7 && h.calls == 0);
    m.velocity = {1048576, 0, 0};
    h.allowed = false;
    m.speed = 65536;
    integrate_unattached(u, m, 8, true, h);
    CHECK(h.calls == 1 && u.cell[0] == 0 && u.position[0] == 1048575 && m.speed == 32768);
    h.allowed = true;
    h.calls = 0;
    m.velocity = {1048576, 0, 0};
    integrate_unattached(u, m, 9, true, h);
    CHECK(h.calls == 1234 && u.cell[0] == 1 && u.position[0] == 2097151);
    u = {};
    m = {};
    h.calls = 0;
    u.footprint = {1, 1};
    u.position = {524288, 0, 524288};
    u.flags = 1;
    write_position(u, m, {589824, 16, 524288}, 1, h);
    CHECK(h.calls == 0 && u.position[0] == 589824 && (u.flags & position_dirty) != 0);
    h.calls = 0;
    u.flags = 1;
    write_position(u, m, {0x180000, 0, 524288}, 1, h);
    CHECK(h.calls == 234 && u.cell[0] == 1 && (u.flags & occupancy_mask) == 1);
    const auto toward = oa::base::game_math::direction(0, 1);
    CHECK(facing_toward(0, 0, 0, 0x100000, toward));
    CHECK(!facing_toward(0, 0, 0, 0x100000, static_cast<uint16_t>(toward + 0x8000)));
    auto aimed = aim_velocity(0, 0, 65536);
    CHECK(aimed[0] == 0 && aimed[1] == 0 && aimed[2] == -65536);
    aimed = aim_velocity(0x4000, 0, 65536);
    CHECK(aimed[0] == -65536 && aimed[1] == 0 && aimed[2] == 0);
    aimed = aim_velocity(0, 0x4000, 65536);
    CHECK(aimed[0] == 0 && aimed[1] == 65536 && aimed[2] == 0);
    constexpr uint16_t heading = 0x1234, pitch = 0x0555;
    constexpr Fixed magnitude = -80000;
    aimed = aim_velocity(heading, pitch, magnitude);
    const auto level = cosine_scaled(pitch, magnitude);
    const auto neg = [](Fixed value) {
        return std::bit_cast<Fixed>(0u - static_cast<uint32_t>(value));
    };
    CHECK(aimed[1] == sine_scaled(pitch, magnitude));
    CHECK(aimed[0] == neg(sine_scaled(heading, level)));
    CHECK(aimed[2] == neg(cosine_scaled(heading, level)));
    const std::array<Fixed, 3> origin{0, 0, 0};
    auto angles = aim_angles(origin, {0, 0, 65536});
    CHECK(angles.heading == 0x8000 && angles.pitch == 0);
    angles = aim_angles(origin, {65536, 0, 0});
    CHECK(angles.heading == 0xc000 && angles.pitch == 0);
    angles = aim_angles(origin, {0, 65536, 0});
    CHECK(angles.pitch == 16384);
    angles = aim_angles(origin, {0, 65536, 65536});
    CHECK(angles.heading == 0x8000);
    CHECK(angles.pitch == oa::base::game_math::direction(1, 1));
    // Only the high word of the Y delta is kept, so -1 and -65536 match.
    CHECK(aim_angles(origin, {0, 1, 65536}).pitch == angles.pitch);
    angles = aim_angles({65536, 131072, 0}, {65536, 65536, 65536});
    CHECK(angles.heading == 0x8000);
    CHECK(angles.pitch == oa::base::game_math::direction(-1, 1));

    auto flat = [](uint8_t height) {
        oa::formats::tnt::Map map;
        map.attribute_width = 2;
        map.attribute_height = 2;
        map.attributes.assign(4, {});
        map.sea_level = 90;
        for (auto& attribute : map.attributes)
            attribute.height = height;
        return map;
    };
    const auto below_map = flat(40);
    const auto equal_map = flat(90);
    const auto above_map = flat(140);
    const Terrain below(below_map);
    const Terrain equal(equal_map);
    const Terrain above(above_map);
    CHECK(surface_height(below, 0, 0) == 90);
    CHECK(surface_height(below, 7 * 65536 + 0x8000, 3 * 65536) == 90);
    CHECK(surface_height(below, -1, 0) == 90);
    CHECK(surface_height(equal, 4 * 65536, 4 * 65536) == 90);
    CHECK(surface_height(above, 65536, 2 * 65536) == 140);
}
