// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build sites with a narrow map and definitions stored depth first.

#include "oa/sim/build_site.hpp"
#include "oa/test/check.hpp"

namespace {

struct Definition {
    int16_t footprint_z{};
    uint16_t motion{};
    int16_t footprint_x{};
};

struct Terrain {
    uint8_t rows{};
    uint8_t levels[8]{};
    uint16_t columns{};
};

void check_site() {
    const Definition types[] = {{1, 2, 1}, {2, 0, 3}};
    const Terrain terrain{4, {0, 1, 2, 3, 4, 5, 6, 128}, 2};
    int32_t x = 0x2fffff;
    int32_t y = 0x123;
    int32_t z = 0x380000;
    int calls = 0;
    const auto height = [&](const Terrain& map,
                            const Definition& def,
                            oa::sim::build_site::Origin origin) -> uint8_t {
        ++calls;
        OA_CHECK(&map == &terrain && &def == &types[1]);
        OA_CHECK(x == 0x280000 && y == 0x123 && z == 0x400000);
        OA_CHECK(origin.x == 1 && origin.z == 3);
        if (origin.x < 0 || origin.x >= map.columns || origin.z < 0 || origin.z >= map.rows)
            return 0;
        return map.levels[origin.z * map.columns + origin.x];
    };
    for (const auto& type : types) {
        oa::sim::build_site::snap_to_build_grid(type, type.motion, x, y, z, terrain, height);
        if (type.motion != 0) {
            OA_CHECK(calls == 0);
            OA_CHECK(x == 0x2fffff && y == 0x123 && z == 0x380000);
        }
    }
    OA_CHECK(calls == 1);
    OA_CHECK(x == 0x280000 && y == 0x800000 && z == 0x400000);
}

} // namespace

int main() {
    check_site();
    return oa::test::check_exit_status();
}
