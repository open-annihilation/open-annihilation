// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Directly above the destination the sink rate still matches the climb rate.
#include "oa/sim/air/flight.hpp"
#include "oa/test/check.hpp"

namespace {
namespace movement = oa::sim::unit_movement;

struct Landing : movement::Host {
    bool allowed = false;

    bool can_occupy(const movement::Unit&, std::array<int16_t, 2>, uint8_t) override {
        return allowed;
    }

    void remove_occupancy(movement::Unit&) override {}

    void insert_occupancy(movement::Unit&) override {}

    void update_spatial_membership(movement::Unit&) override {}
};

void landing() {
    Landing ground;
    movement::Unit unit{};
    unit.flags = 2;
    unit.footprint = {1, 1};
    unit.position = {524288, 0, 524288};
    movement::Movement motion{};
    movement::integrate_unattached(unit, motion, 7, true, ground);
    OA_CHECK(unit.flags == 65538 && motion.flags == 4);
    ground.allowed = true;
    movement::integrate_unattached(unit, motion, 8, true, ground);
    OA_CHECK(unit.flags == 65536 && motion.flags == 0);
}

void brake_and_bank() {
    movement::Unit unit{};
    movement::Movement motion{};
    motion.flags = 2;
    // The exact length is halfway between adjacent floats. The scaled
    // length rounds up here, which changes the amount redirected onto Z.
    motion.velocity = {974111, 0, 16998000};
    oa::UnitDef def{};
    def.pitch_scale = 65536;
    def.bank_scale = 32768;
    std::array<int32_t, 3> filtered{};
    int16_t bank{};
    oa::sim::air::air_flight_step(unit, motion, filtered, {}, def, 0x1fdb, false, &bank);
    OA_CHECK(motion.velocity[2] == -17025890);
    OA_CHECK(filtered[0] == -974111 && filtered[2] == -34023890);
    OA_CHECK(bank == 13014 && unit.pitch == 14654);
}

int32_t vertical_step(int32_t height, int32_t speed, int32_t maximum = 0x80000) {
    oa::sim::unit_movement::Unit unit{};
    unit.position[1] = height;
    oa::sim::unit_movement::Movement motion{};
    motion.flags = 2;
    motion.speed = speed;
    oa::UnitDef def{};
    def.acceleration = 0x2000;
    def.max_velocity = maximum;
    def.brake_rate = 0x60000;
    std::array<int32_t, 3> filtered{};
    oa::sim::air::air_flight_step(unit, motion, filtered, {}, def, 0x1fdb, false, nullptr);
    return motion.velocity[1];
}
} // namespace

int main() {
    brake_and_bank();
    landing();
    OA_CHECK(vertical_step(-0x100000, 0) == 0x10000);
    OA_CHECK(vertical_step(0x100000, 0) == -vertical_step(-0x100000, 0));
    OA_CHECK(vertical_step(0x100000, 0x60000) == -vertical_step(-0x100000, 0x60000));
    OA_CHECK(vertical_step(-0x100000, 0, 0) == 0x10000);
    return oa::test::check_exit_status();
}
