// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build orders leave height alone. Mission placement also checks the unit type.

#include "combat_fixture.hpp"
#include "oa/sim/match_runtime/construction_orders.hpp"
#include "oa/test/check.hpp"

int main() {
    oa::sim::ground_orders::Point site{0x2fffff, 0x123, 0x380000};
    oa::sim::match_runtime::snap_build_position(site, 3, 2);
    OA_CHECK(site[0] == 0x280000 && site[1] == 0x123 && site[2] == 0x400000);

    combat_fixture::Fixture fixture;
    auto& match = *fixture.match;
    auto& world = match.state();
    oa::FixedVec3 point{0x111, 0x222, 0x333};
    match.snap_to_build_grid(0, point);
    OA_CHECK(point.x == 0x111 && point.y == 0x222 && point.z == 0x333);
    match.snap_to_build_grid(1, point);
    OA_CHECK(point.x == 0x111 && point.y == 0x222 && point.z == 0x333);

    // Keep the same structure record just outside, then inside, the active table.
    world.unit_defs[1].bm_code = 0;
    const auto count = world.unit_def_count;
    world.unit_def_count = 1;
    match.snap_to_build_grid(1, point);
    OA_CHECK(point.x == 0x111 && point.y == 0x222 && point.z == 0x333);
    world.unit_def_count = count;
    match.snap_to_build_grid(1, point);
    OA_CHECK(point.x == 0x80000 && point.y == 0 && point.z == 0x80000);
    return oa::test::check_exit_status();
}
