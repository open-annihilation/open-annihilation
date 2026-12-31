// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The parts of ui.megamap that read this game's records and draw on its full
// map: the features shown, the rings of a unit's ranges, and the lines, boxes
// and dots laid over the units. The layout and the shrunk pictures are
// oa/ui/megamap.hpp's.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/present/drawing/radar.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::ui::hud {

/// The palette indices the full map's marks are drawn in.
struct MegamapInks {
    uint8_t sensor{}; ///< radar rings, orders and queued buildings
    uint8_t weapon{}; ///< weapon ranges
    uint8_t shot{};   ///< shots in flight
};

/// The full map's picture as a canvas: marks are cut to the map's rectangle
/// in it, so none reaches the bars.
struct MegamapCanvas {
    std::span<uint8_t> pixels{}; ///< palette indices, `pitch` apart by row
    int32_t pitch{};             ///< bytes from one row to the next
    /// The fitted map: its corner in the picture, its size, and the map
    /// pixels it stands for.
    oa::present::drawing::RadarProjection map{};
};

/// Tells whether the full map draws a feature: a sacred site, or one that can
/// be neither destroyed nor reclaimed, such as a rock. Trees, wrecks and other
/// features that can go are not drawn.
/// @param feature the feature's definition
/// @return true when its picture is drawn
[[nodiscard]] bool megamap_draws_feature(const KingdomsFeature& feature) noexcept;

/// Colours one pixel of the map's rectangle; one outside it is left out.
/// @param[in,out] canvas the picture
/// @param x column in the picture
/// @param y row in the picture
/// @param ink palette index
void megamap_dot(MegamapCanvas& canvas, int32_t x, int32_t y, uint8_t ink) noexcept;

/// Draws a line cut to the map's rectangle.
/// @param[in,out] canvas the picture
/// @param from the first end's column and row
/// @param to the last end's
/// @param ink palette index
/// @param dashes pixels drawn and then left out by turns; 0 draws them all
/// @param phase pixels the dashes are moved along the line
void megamap_line(
    MegamapCanvas& canvas,
    std::array<int32_t, 2> from,
    std::array<int32_t, 2> to,
    uint8_t ink,
    int32_t dashes = 0,
    int32_t phase = 0
) noexcept;

/// Draws a ring of 32 chords round a place on the map.
/// @param[in,out] canvas the picture
/// @param centre the centre's column and row
/// @param radius map pixels; one that comes to less than a pixel draws nothing
/// @param ink palette index
void megamap_ring(
    MegamapCanvas& canvas, std::array<int32_t, 2> centre, int32_t radius, uint8_t ink
) noexcept;

/// Draws a building's footprint round its site, a pixel or more each way.
/// @param[in,out] canvas the picture
/// @param centre the site's column and row
/// @param columns the footprint in cells across
/// @param rows the footprint in cells down
/// @param ink palette index
void megamap_site(
    MegamapCanvas& canvas, std::array<int32_t, 2> centre, int32_t columns, int32_t rows, uint8_t ink
) noexcept;

/// Lists the reach of each weapon a unit has, in slot order.
/// @param unit the unit
/// @param weapons the match's weapons, with the reserved first entry
/// @param[out] reach map pixels, the first `count` of them filled
/// @return how many were filled
[[nodiscard]] std::size_t megamap_weapon_reach(
    const KingdomsUnit& unit, std::span<const KingdomsWeapon> weapons, std::array<int32_t, 3>& reach
) noexcept;

} // namespace oa::kingdoms::ui::hud
