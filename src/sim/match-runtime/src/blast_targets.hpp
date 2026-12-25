// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How a shot's contact test and its blast reach aircraft the map's cells do
// not hold: those past its edge (air.off-map-targets) and those over a cell
// another aircraft holds (weapons.stacked-aircraft-damage).
#pragma once

#include "oa/core/unit.h"
#include "oa/sim/match_runtime.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::sim::match_runtime {

/// Tells whether a unit is alive and in the air.
///
/// @param unit the unit
/// @return true for a live airborne unit not about to be removed
inline bool airborne(const oa::Unit& unit) noexcept {
    constexpr uint32_t layer_air = 2; // OA_UNIT_FLAG_OCCUPANCY_MASK of an airborne unit
    return unit.type_index != 0 && oa::unit_is_live_target(unit.flags) &&
           (unit.flags & OA_UNIT_FLAG_OCCUPANCY_MASK) == layer_air;
}

template <class Visit>
void Match::visit_off_map_aircraft(Visit&& visit) {
    uint32_t index = spatial_.outside_bucket.head;
    for (std::size_t steps = 0; index != 0 && index < slots_.size() && steps < slots_.size();
         ++steps) {
        auto& slot = slots_[index];
        // Read before the visit, which may take the unit out of the chain.
        index = oa::oa_unit_slot_from_ref(slot.record.attach_next);
        if (slot.unit != nullptr && airborne(slot.record) && within_off_map_margin(slot.record) &&
            !visit(slot))
            return;
    }
}

template <class Strike>
void Match::strike_stacked_aircraft(int32_t cell_x, int32_t cell_z, Strike&& strike) {
    const auto most = rules().weapons.stacked_aircraft_damage.extra_per_cell;
    int32_t found = 0;
    for (std::size_t at = 0; at < stacked_aircraft_count_ && found < most; ++at) {
        const auto index = stacked_aircraft_[at];
        const auto& unit = slots_[index].record;
        if (cell_x < unit.cell_x || cell_x >= unit.cell_x + unit.footprint_x ||
            cell_z < unit.cell_z || cell_z >= unit.cell_z + unit.footprint_z)
            continue;
        ++found;
        strike(index);
    }
}

} // namespace oa::sim::match_runtime
