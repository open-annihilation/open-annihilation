// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a player's units have booked of the map, and what a search pays to go
// the same way or the other way through it.
//
// A unit on its way books its route: every second step adds to a count of the
// two-by-two block of cells under the unit's middle, one count for each of the
// eight directions. A later search of the same player pays a little to follow
// the bookings and much to go against them, so a group spreads out and two
// groups that meet pass side by side.
#pragma once

#include "oa/sim/ground_orders/navigator.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace oa::sim::ground_orders {

/// Counts a block keeps, one for each direction of `search_direction_x`.
inline constexpr uint32_t crowd_directions = 8;

/// The speed, in 16.16 world units a tick, the crowd charges are balanced for.
inline constexpr int32_t crowd_middle_speed = 0x18000;

/// The weight the crowd raises no search above: two and a half times the base.
inline constexpr int32_t crowd_weight_limit = 0x3c000;

/// The parts of the charge, against a straight step's cost of 16.
inline constexpr int32_t crowd_charge_along = 2, crowd_charge_against = 24;

/// Returns the direction nearest to a line's.
///
/// @param dx columns the line spans
/// @param dz rows the line spans
/// @return the direction, 0 to 7; 0 for a line of no length
[[nodiscard]] uint8_t line_direction(int32_t dx, int32_t dz) noexcept;

/// Returns the steps of a line: its longer side.
///
/// @param dx columns the line spans
/// @param dz rows the line spans
/// @return the steps
[[nodiscard]] int32_t line_steps(int32_t dx, int32_t dz) noexcept;

/// Returns the block under a footprint's middle, along one axis.
///
/// @param cell the footprint's first cell
/// @param footprint the footprint's cells along the axis
/// @return the block
[[nodiscard]] int32_t crowd_block(int32_t cell, int32_t footprint) noexcept;

/// Returns what a unit adds to a block beside its route; the middle gets twice as much.
///
/// A slow unit stays longer in a block, so it books more.
///
/// @param speed the unit type's top speed, 16.16 world units a tick
/// @return the amount, 2 to 12
[[nodiscard]] uint8_t crowd_amount(int32_t speed) noexcept;

/// Returns how much a searching unit minds the crowd.
///
/// @param speed the unit type's top speed, 16.16 world units a tick
/// @return the factor, 8 to 40
[[nodiscard]] int32_t crowd_care(int32_t speed) noexcept;

/// A player's counts, as a search reads them.
struct CrowdView {
    const uint16_t* counts{}; ///< crowd_directions counts a block, row by row; null for no crowd
    int32_t columns{};        ///< blocks in a row
    int32_t rows{};           ///< rows of blocks
    int32_t footprint_x{};    ///< the searching class's footprint width in cells
    int32_t footprint_z{};    ///< the searching class's footprint depth in cells
    int32_t care{};           ///< crowd_care of the searching unit
};

/// Returns what a step onto a cell costs for the routes booked through it.
///
/// @param view the player's counts and the searching unit
/// @param x column stepped onto
/// @param z row stepped onto
/// @param direction the step's direction, 0 to 7
/// @param against what a booking the other way costs
/// @return the cost; 0 without a crowd and off the map
[[nodiscard]] int32_t crowd_charge(
    const CrowdView& view,
    int32_t x,
    int32_t z,
    uint32_t direction,
    int32_t against = crowd_charge_against
) noexcept;

/// Returns a search's distance weight, raised by the crowd on the straight way to its goal.
///
/// Charged ground costs more than the distance estimate says, and a search
/// that underestimates opens far more cells. The way is looked at every fourth
/// step, every booking counted as one going along.
///
/// @param view the player's counts and the searching unit
/// @param weight the weight before the crowd, 16.16
/// @param start the search's first cell
/// @param goal the middle of its goal
/// @return the weight, at most crowd_weight_limit unless it was already above that
[[nodiscard]] int32_t crowd_weight(
    const CrowdView& view, int32_t weight, std::array<int32_t, 2> start, std::array<int32_t, 2> goal
) noexcept;

/// A route as it stands booked: from a step of one of its legs to its end.
///
/// Kept in saves as it is, so it holds no pointer and no padding.
struct BookedRoute {
    std::array<std::array<int16_t, 2>, navigation_capacity> corners{}; ///< cells
    uint8_t count{};       ///< corners; 0 when nothing is booked
    uint8_t amount{};      ///< crowd_amount of the unit
    uint8_t footprint_x{}; ///< footprint width in cells
    uint8_t footprint_z{}; ///< footprint depth in cells
    uint8_t leg{};         ///< the leg the booking starts on
    uint8_t player{};      ///< the player whose counts hold it
    int16_t step{};        ///< the step of that leg it starts at
};

static_assert(sizeof(BookedRoute) == 88);

/// Describes a found route for booking.
///
/// @param points the route, world points; those past navigation_capacity are left out
/// @param footprint_x footprint width in cells
/// @param footprint_z footprint depth in cells
/// @param amount crowd_amount of the unit
/// @param player the unit's player
/// @return the route, booked nowhere yet
[[nodiscard]] BookedRoute booked_route(
    std::span<const RoutePoint> points,
    int32_t footprint_x,
    int32_t footprint_z,
    uint8_t amount,
    uint8_t player
) noexcept;

/// Tests whether a booked route read from a save can be used.
///
/// @param route the route
/// @return true when every field is in range
[[nodiscard]] bool booked_route_valid(const BookedRoute& route) noexcept;

/// A player's counts, as bookings change them. They wrap at 16 bits, and what
/// is given back wraps them back.
struct CrowdCounts {
    uint16_t* counts{}; ///< crowd_directions counts a block, row by row
    int32_t columns{};  ///< blocks in a row
    int32_t rows{};     ///< rows of blocks
};

/// Adds what is left of a route to the counts.
///
/// @param crowd the player's counts
/// @param route the route
void book_route(const CrowdCounts& crowd, const BookedRoute& route) noexcept;

/// Takes what is left of a route from the counts and empties it.
///
/// @param crowd the player's counts
/// @param[in,out] route the route
void give_back_route(const CrowdCounts& crowd, BookedRoute& route) noexcept;

/// Gives back what a unit has passed of its booked route, or all of it when
/// the unit follows another.
///
/// @param crowd the player's counts
/// @param[in,out] route the route
/// @param navigation the unit's navigator; null for a unit without one
/// @param cell the unit's cell
void follow_route(
    const CrowdCounts& crowd,
    BookedRoute& route,
    const Navigation* navigation,
    std::array<int32_t, 2> cell
) noexcept;

} // namespace oa::sim::ground_orders
