// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Takes the needless corners out of a found route.
//
// A search with a raised distance weight finds a way sooner, but leaves turns
// in it that go round nothing. A stretch of the route gives way to one
// diagonal and one straight line where those cost less by the search's own
// charges.
#pragma once

#include "oa/sim/ai_shared/path_search.hpp"

#include <array>
#include <cstdint>

namespace oa::sim::ground_orders {

/// What entering a cell costs beside the step and the turn.
struct EntryCosts {
    const void* context{};
    /// Returns the cost of entering a cell.
    ///
    /// @param context EntryCosts::context
    /// @param x column entered
    /// @param z row entered
    /// @param direction the step's direction, 0 to 7
    /// @return the cost, or less than 0 for a blocked cell
    int32_t (*enter)(const void* context, int32_t x, int32_t z, uint32_t direction){};
};

/// A route's corners in cells, the start first.
struct RouteCornerList {
    std::array<ai_shared::RouteCell, ai_shared::route_corner_limit> corners{};
    uint32_t count{}; ///< corners in use
};

/// Straightens a route.
///
/// From each corner on, the longest stretch that two lines walk for less gives
/// way to them. The route keeps its ends, never gets longer, never enters a
/// blocked cell and never costs more. It is cut off at the first corner past
/// navigation_capacity, all a navigator holds. A route with a line in none of
/// the eight directions, or through a blocked cell, stays as it is.
///
/// @param costs what entering a cell costs
/// @param heading_direction the direction the unit faces at the start
/// @param[in,out] route the route
void straighten_route(
    const EntryCosts& costs, uint8_t heading_direction, RouteCornerList& route
) noexcept;

} // namespace oa::sim::ground_orders
