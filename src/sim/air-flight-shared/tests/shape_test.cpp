// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Exercise the flight, ground and steering steps on the middle of three differently laid out
// records.
#include "oa/sim/air_flight_shared/steering.hpp"
#include "oa/test/check.hpp"

namespace {
namespace flight = oa::sim::air_flight_shared;

struct Body {
    uint32_t flags{};
    uint16_t pitch{};
    flight::Cell footprint{};
    uint16_t heading{};
    flight::Cell cell{};
    flight::Vector position{};
};

struct Drift {
    int16_t turn{};
    uint32_t flags{};
    uint32_t last_motion_tick{};
    int32_t speed{};
    flight::Vector velocity{};
};

struct OpenMap {
    int& stage;

    bool local() const { return true; }

    bool can_occupy(flight::Cell cell, uint8_t mode) const {
        OA_CHECK(cell[0] == 4 && cell[1] == 3 && mode == 2);
        return true;
    }

    void clear() const { OA_CHECK(stage++ == 0); }

    void link() const { OA_CHECK(stage++ == 1); }

    void update() const { OA_CHECK(stage++ == 2); }

    int32_t speed_limit() const { return 301005; }
};

/// Turns and paces the middle record of three.
///
/// The limited turn and the speed and velocity on the climb are those of two recorded Kingdoms
/// steers, "turn scaled by the water" and "far aim on a climb".
void check_ground_steering() {
    constexpr uint32_t heading_changed = 0x4000;
    Body bodies[3]{};
    Drift drifts[3]{};
    auto& body = bodies[1];
    auto& drift = drifts[1];
    OA_CHECK(flight::turn_heading(body, 0, 350, heading_changed) == 0);
    OA_CHECK(body.heading == 0 && body.flags == 0);
    OA_CHECK(flight::turn_heading(body, 4836, 350, heading_changed) == 350);
    OA_CHECK(body.heading == 350 && body.flags == heading_changed);

    body.heading = 65349;
    body.pitch = 0x2400;
    drift.speed = 196608;
    const auto limit = [&](int32_t percent) {
        OA_CHECK(percent == 20 && drift.speed == 200704);
        return 196608 * percent / 100;
    };
    flight::change_speed(body, drift, 4096, flight::ArrayFields{}, limit);
    OA_CHECK(drift.speed == 39321);
    OA_CHECK((drift.velocity == flight::Vector{965, 0, -39311}));
    OA_CHECK(bodies[0].flags == 0 && bodies[2].flags == 0);
    OA_CHECK(drifts[0].speed == 0 && drifts[2].speed == 0);
}
} // namespace

int main() {
    check_ground_steering();

    Body bodies[3]{};
    Drift drifts[3]{};
    auto& body = bodies[1];
    auto& drift = drifts[1];
    body.heading = 8121;
    flight::Vector filtered{73315, -10171, 41421};
    const auto bank =
        flight::attitude(body, filtered, {21218, -10103, 89023}, 35123, -81223, 86374);
    OA_CHECK(bank == 0x662 && body.pitch == 0xf1ba);
    OA_CHECK((filtered == flight::Vector{90867, -19766, 128372}));

    drift.flags = 2;
    drift.velocity = {134567, -21123, -45213};
    drift.speed = 420117;
    const auto aim = [] {
        const int32_t damping = int32_t(12221.0 / 301005 * 65536);
        return flight::Steering{
            {6681994, 661128, -1777173}, -55617, 91233, 8003, 12221, 90018, damping, false
        };
    };
    const auto turn = [](int16_t step) { OA_CHECK(step == -118); };
    const auto changed = [](flight::Vector delta) {
        OA_CHECK((delta == flight::Vector{-69428, 126152, -14532}));
    };
    flight::step_velocity(
        body, drift, {flight::SteeringRounding::gain, 2}, flight::ArrayFields{}, aim, turn, changed
    );
    OA_CHECK((drift.velocity == flight::Vector{65139, 105029, -59745}));
    OA_CHECK(drift.speed == 137272);

    body.position = {0x400000, 51, 0x400000};
    body.cell = {3, 3};
    body.footprint = {2, 2};
    body.flags = 1;
    drift.flags = 14;
    drift.velocity = {0x100000, 21, -0x50000};
    int stage = 0;
    flight::integrate_unattached(
        body, drift, 32543, {0x4000, 8, 0x40000, 5}, flight::ArrayFields{}, OpenMap{stage}
    );
    OA_CHECK(stage == 3);
    OA_CHECK((body.position == flight::Vector{5242880, 72, 3866624}));
    OA_CHECK(body.cell[0] == 4 && body.cell[1] == 3 && body.flags == 16386);
    OA_CHECK(drift.flags == 2 && drift.last_motion_tick == 32543);
    OA_CHECK(bodies[0].flags == 0 && bodies[2].flags == 0);
    OA_CHECK(drifts[0].speed == 0 && drifts[2].speed == 0);
    return oa::test::check_exit_status();
}
