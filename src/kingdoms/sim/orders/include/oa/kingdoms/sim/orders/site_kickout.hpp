// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// A builder that waits for its site sends its player's own units off it
// (orders.build-site-kickout).

#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::orders {

/// What clearing a site needs of the match.
struct SiteKickout {
    const map::MapWorld* map{};
    const map::FootprintHooks* footprint{};
    void* context{};
    /// Returns a unit's definition.
    const KingdomsUnitDef* (*definition_of)(void* context, const KingdomsUnit& unit){};
    /// Returns the order a unit carries out, or null without one.
    const KingdomsOrder* (*order_of)(void* context, const KingdomsUnit& unit){};
    /// Returns the kind of an order by its name, or 0.
    uint8_t (*kind_named)(void* context, const char* name){};
    /// Gives a unit a move in place of what it does. `point` holds x, the height and z.
    void (*give_move)(void* context, KingdomsUnit& unit, uint8_t kind, const int32_t* point){};
};

/// Tells whether only units of one seat that can move hold a building's cells.
///
/// @param seat the seat
/// @param built the building
/// @param cells its first cell, x in the low half and z in the high half
/// @param world the map
/// @return true when no cell is held by another seat's unit or by a building
[[nodiscard]] bool only_own_movers(
    uint8_t seat, const KingdomsUnitDef& built, uint32_t cells, const map::MapWorld& world
);

/// Orders the builder's player's units off the cells of its site.
///
/// An idle unit moves, and so does one whose last order is a move that ends on the site. Each goes
/// to a free spot near the site, on the side it stands on. Any other unit stays.
///
/// @param builder the builder that waits
/// @param built the building
/// @param cells the building's first cell, x in the low half and z in the high half
/// @param env the match
/// @return how many units were sent
int32_t clear_build_site(
    const KingdomsUnit& builder,
    const KingdomsUnitDef& built,
    uint32_t cells,
    const SiteKickout& env
);

} // namespace oa::kingdoms::sim::orders
