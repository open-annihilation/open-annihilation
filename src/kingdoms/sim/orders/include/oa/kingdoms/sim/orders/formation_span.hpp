// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad centres, areas and movement limits.
#pragma once

#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// All formation span routines have bodies.
inline constexpr std::array<std::string_view, 0> formation_span_not_implemented{};

/// A seat keeps slot zero before its numbered formations.
using FormationSlots = std::array<SquadSlot, seat_squad_slots>;

/// Records named by a unit for a formation query. The order is the head of
/// the node list. A seat with a squad table supplies all its slots.
struct FormationView {
    const KingdomsPlayer* seat{};
    const SquadSlot* slots{};
    const KingdomsUnitDef* definition{};
    const KingdomsOrder* order{};
};

/// Resolves match references. A missing binding or unresolved nonzero
/// reference ends the program at the first use and names the lookup.
struct FormationHooks {
    void* context{};
    /// Inclusive unit range named by the seat. A null pair is an empty range.
    map::UnitWindow (*units)(void* context, const KingdomsPlayer& seat){};
    /// Seat owning a unit.
    const KingdomsPlayer* (*player)(void* context, oa_ref32 seat){};
    /// Writable formation records named by a seat.
    FormationSlots* (*slots)(void* context, oa_ref32 squads){};
    /// Type, movement traits and fixed-point speed scales.
    const KingdomsUnitDef* (*definition)(void* context, oa_ref32 type){};
    /// First order on the unit.
    const KingdomsOrder* (*order)(void* context, oa_ref32 head){};
    /// Motion naming the navigator and surface.
    const movement::Motion* (*motion)(void* context, oa_ref32 motion){};
    /// Navigator whose held and changed marks the scan updates. Returns null for
    /// another path layout. The resolver must reject unknown references.
    movement::Navigator* (*navigator)(void* context, oa_ref32 navigator){};
};

/// Rebuilds formation tallies, slows squads for stragglers and marks changed paths.
/// The scan visits the ten seats in order. Only watched slots collect units.
/// Empty groups keep their last centre. Sending seats clear dirty marks after
/// notifying the units, including units of a squad that just became inactive.
///
/// @param game player records and the network send switch
/// @param hooks match lookups for unit ranges, squad records, motion and orders
void sim_scan_live_units(const KingdomsGame& game, const FormationHooks& hooks);

/// Finds the squad centre used by a formation order.
/// Flyers join the nearer surface roster, preferring ground on ties. This
/// always includes the flyer. Otherwise only a nonempty listed group blends.
///
/// @param[out] out centre in 16.16 world coordinates, zero without motion
/// @param unit member whose movement kind selects the group
/// @param blend nonzero includes the unit in a listed average
/// @param listed nonzero prefers listed members to the whole roster
/// @param view records named by the unit
/// @return the address of out
/// @quirk A blended ground list uses its new X coordinate for Y too.
[[nodiscard]] map::CellPoint* sim_order_span_point(
    map::CellPoint& out,
    const KingdomsUnit& unit,
    int32_t blend,
    int32_t listed,
    const FormationView& view
);

/// Computes the footprint area for a formation order.
/// A flyer joining a surface roster uses at least the full air roster's area.
///
/// @param unit member whose movement kind selects the group
/// @param include nonzero adds this unit's footprint to a nonempty listed group
/// @param listed nonzero prefers listed members to the whole roster
/// @param view records named by the unit
/// @return area in map cells, or one without motion
[[nodiscard]] int32_t sim_order_span(
    const KingdomsUnit& unit, int32_t include, int32_t listed, const FormationView& view
);

/// Tests whether a unit has strayed beyond the formation limit.
/// An empty list loosens the limit by one level. Flyers double the area
/// after the minimum has been applied.
///
/// @param unit member to check
/// @param listed nonzero prefers listed members
/// @param level tolerance from 1 (tightest) to 5 (loosest)
/// @param view records named by the unit
/// @return one strictly outside the limit, zero inside, without motion or
///         occupancy, or for a level outside the accepted range
[[nodiscard]] int32_t sim_order_within_span(
    const KingdomsUnit& unit, int32_t listed, int32_t level, const FormationView& view
);

} // namespace oa::kingdoms::sim::orders
