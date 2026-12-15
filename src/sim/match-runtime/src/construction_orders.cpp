// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/match_runtime/construction_orders.hpp"
#include "oa/sim/build_site.hpp"

namespace oa::sim::match_runtime {

void snap_build_position(
    sim::ground_orders::Point& destination, int16_t footprint_x, int16_t footprint_z
) {
    build_site::snap_build_position(destination[0], destination[2], footprint_x, footprint_z);
}

} // namespace oa::sim::match_runtime
