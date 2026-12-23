// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match's unit-value read passes the selector and its two operands
// through in that order. A piece read uses the first operand; a ground-height
// read uses the packed position in the first operand and ignores the second.

#include "oa/sim/match_runtime/script.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>

namespace mr = oa::sim::match_runtime;

struct Values : mr::UnitValueHost {
    std::array<uint32_t, 3> piece_world_position(oa::sim::unit_spawn::Slot&, uint32_t) override {
        return {0x120000, 0x40000, 0xfffe0000};
    }

    uint16_t direction_to(uint32_t, uint32_t) override { return 10; }

    uint32_t distance(uint32_t, uint32_t) override { return 20; }

    int32_t sample_terrain_height(uint32_t x, uint32_t z) override {
        OA_CHECK(x == 0x130000 && z == 0xfffe0000);
        return 42;
    }

    void set_activation(oa::sim::unit_spawn::Slot&, uint8_t, bool) override {}

    void set_yard_open(oa::sim::unit_spawn::Slot&, int32_t) override {}
};

int main() {
    oa::sim::unit_spawn::LegacyWorld world(2);
    world.types()[1].simulation.maximum_health = 100;
    world.load_types();
    auto& unit = world.unit(0);
    unit.type = &world.types()[1].simulation;
    unit.health = 25;
    auto slots = world.views().slots();
    auto& state = world.state();
    Values values;
    OA_CHECK(mr::get_unit_value(state, slots[0], slots, 4, 0, 0, values) == 25);
    OA_CHECK(mr::get_unit_value(state, slots[0], slots, 7, 0, 0, values) == 0x11fffe);
    OA_CHECK(mr::get_unit_value(state, slots[0], slots, 16, 0x12fffe, 0, values) == 42 * 65536);
    return oa::test::check_exit_status();
}
