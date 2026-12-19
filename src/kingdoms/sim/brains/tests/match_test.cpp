// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The world digest is a pure function of the tick and the live units.
#include "oa/kingdoms/sim/brains.hpp"

#include "oa/test/check.hpp"

#include <cstdint>

int main() {
    using oa::kingdoms::sim::brains::DigestUnit;
    using oa::kingdoms::sim::brains::world_digest;

    DigestUnit unit{};
    unit.slot = 1;
    unit.x = 4;
    unit.y = 5;
    unit.z = 6;
    unit.health = 90;
    unit.mana_bits = 0x40800000u;
    unit.flags = 0x01000000u;
    OA_CHECK(world_digest(&unit, 1, 5) == 0xde6455d37d898a2aULL);
    OA_CHECK(world_digest(nullptr, 0, 3) == 0x49ab347a77de9d46ULL);
    OA_CHECK(world_digest(nullptr, -1, 3) == 0x49ab347a77de9d46ULL);
    OA_CHECK(world_digest(nullptr, 4, 3) == 0x49ab347a77de9d46ULL);
    unit.health = 89;
    OA_CHECK(world_digest(&unit, 1, 5) == 0xd3a7db73d857c641ULL);
    return oa::test::check_exit_status();
}
