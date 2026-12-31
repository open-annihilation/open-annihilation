// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where a unit goes that must leave a building site.
#include "oa/sim/site_clearing.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>

namespace {

namespace clearing = oa::sim::site_clearing;

/// The first free spot lies at the start angle on the first ring; with that way closed it lies on
/// the other side, and with nothing free there is none.
void free_spots() {
    constexpr int32_t middle = 500, radius = 48;
    constexpr uint16_t toward_x = 0x4000;
    const auto ahead = clearing::find_spot(middle, middle, radius, toward_x, [](int32_t, int32_t) {
        return true;
    });
    OA_CHECK(ahead && (*ahead)[0] > middle + radius - 2 && (*ahead)[1] == middle);
    const auto behind =
        clearing::find_spot(middle, middle, radius, toward_x, [](int32_t x, int32_t) {
            return x < middle - radius / 2;
        });
    OA_CHECK(behind && (*behind)[0] < middle - radius / 2);
    OA_CHECK(!clearing::find_spot(middle, middle, radius, toward_x, [](int32_t, int32_t) {
        return false;
    }));
}

} // namespace

int main() {
    free_spots();
    return oa::test::check_exit_status();
}
