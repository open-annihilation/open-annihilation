// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where the units of a drawn move go (ui.move-formations): places spread
// along the line the player drew, and which unit takes which.
#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace oa::app::move_formation {

/// A map position, in map pixels.
struct Place {
    double x{};
    double z{};
    /// Compares both coordinates.
    bool operator==(const Place&) const = default;
};

/// The most units whose places are shared out for the least walking; more
/// than these keep their order along the line instead.
inline constexpr std::size_t matched_units_limit = 200;

/// Spreads places along a drawn line, the same distance apart, the first at
/// its start and the last at its end.
///
/// @param line the points drawn, in order
/// @param count how many places
/// @return the places; none for an empty line, and a line's only point for each
///     place when it has no length
[[nodiscard]] std::vector<Place> spread_along(std::span<const Place> line, std::size_t count);

/// Shares the places out among the units, one each.
///
/// Up to matched_units_limit units take the places that add up to the least
/// squared walking distance. More take them in the order they stand along
/// the direction from the first place to the last.
///
/// @param units where each unit stands
/// @param places as many places as units
/// @return for each unit, the index of its place; empty when the counts differ
[[nodiscard]] std::vector<std::size_t>
share_places(std::span<const Place> units, std::span<const Place> places);

} // namespace oa::app::move_formation
