// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/core/unit/motion.hpp"
#include "oa/sim/air_flight_shared.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::movement {

namespace flight = oa::sim::air_flight_shared;

/// Reads and writes each packed coordinate by value.
struct MotionFields {
    /// Reads the centre in world coordinates.
    static flight::Vector position(const KingdomsUnit& unit) {
        return {unit.pos_x, unit.pos_y, unit.pos_z};
    }

    /// Stores the centre without changing the cell.
    static void set_position(KingdomsUnit& unit, flight::Vector point) {
        unit.pos_x = point[0];
        unit.pos_y = point[1];
        unit.pos_z = point[2];
    }

    /// Reads the displacement for this tick.
    static flight::Vector velocity(const Motion& motion) {
        return {motion.along, motion.cross, motion.lateral};
    }

    /// Stores the displacement in world axes.
    static void set_velocity(Motion& motion, flight::Vector value) {
        motion.along = value[0];
        motion.cross = value[1];
        motion.lateral = value[2];
    }

    /// Reads the width along each map axis.
    static flight::Cell footprint(const KingdomsUnit& unit) {
        return {unit.footprint_x, unit.footprint_z};
    }

    /// Records the tick of the last position or layer change.
    static void moved(Motion& motion, uint32_t tick) { motion.moved_tick = tick; }
};

} // namespace oa::kingdoms::sim::movement
