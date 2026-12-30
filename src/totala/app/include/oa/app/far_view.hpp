// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the battlefield is drawn farther out than its units are drawn whole:
// the far view. The terrain reduced from a pyramid of each tile's means, so
// that a frame of the whole map costs about what a frame at the processor's
// floor costs; and the dots the far view draws for units. How far out the
// view zooms and how far past the map's edges it moves are camera_view.hpp's.
// Pure: no SDL and no Runtime.
#pragma once

#include "oa/app/shell/camera_view.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/platform/job_pool.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace oa::app {

// ---------------------------------------------------------------------------
// The far view's terrain

/// The pyramid's levels: level L holds a texel for each square of 2 to the
/// L map pixels a side, 1 to 5, so that the last holds one texel a tile.
inline constexpr uint8_t first_pyramid_level = 1;
inline constexpr uint8_t last_pyramid_level = 5;

/// Texels of one tile across all its levels: 16x16, 8x8, 4x4, 2x2 and 1x1.
inline constexpr std::size_t pyramid_tile_texels = 16 * 16 + 8 * 8 + 4 * 4 + 2 * 2 + 1;

/// Bytes of one pyramid texel: red, green and blue.
inline constexpr std::size_t pyramid_texel_bytes = 3;

/// Each tile of a map reduced, level by level: every texel the mean of the
/// tile's map pixels it covers in the palette's colours, each channel
/// rounded to the nearest, half up.
struct TerrainPyramid {
    uint32_t tile_count{}; ///< tiles of the map the pyramid was built from
    /// Tile by tile, its levels 1 to 5 in turn, each in rows of its edge.
    std::vector<uint8_t> rgb;
};

/// Builds a map's terrain pyramid in a palette.
///
/// @param map the map; its tile table must hold tile_count tiles
/// @param palette the palette the tiles are shown in, four bytes an entry
/// @return the pyramid; empty when the map's tile table is short
[[nodiscard]] TerrainPyramid
build_terrain_pyramid(const oa::formats::tnt::Map& map, const oa::PaletteBytes& palette);

/// Returns the pyramid level the far view's terrain reads at a zoom: the
/// level whose texels are as large as a screen pixel's share of the map or
/// half of it, so that each screen pixel averages one or two texels each
/// way; within first_pyramid_level and last_pyramid_level.
///
/// @param zoom screen pixels per map pixel, below 1
/// @return the level
[[nodiscard]] uint8_t far_terrain_level(float zoom) noexcept;

/// Averages the terrain under each destination pixel from the pyramid's
/// level for the zoom (far_terrain_level).
///
/// Each destination pixel covers the map pixels the nearest fill's steps
/// give it, at 16.16 screen pixels per map pixel, as the exact box filter's
/// pixels do; it takes the mean of the level's texels whose centres lie in
/// that span, rounded to the nearest. Ground past the shown map, and before
/// it, counts as black, as the nearest fill paints it. The rows are
/// averaged in bands on the pool's threads, or in order without one.
///
/// @param map the map
/// @param pyramid the map's pyramid (build_terrain_pyramid)
/// @param source_x map column of the first destination pixel; below 0 left of the map
/// @param source_y map row of the first destination pixel; below 0 above the map
/// @param shown_width map pixels across the view may show
/// @param shown_height map pixels down the view may show
/// @param dest_width destination pixels across
/// @param dest_height destination pixels down
/// @param zoom destination pixels per map pixel, below 1
/// @param[out] dest_rgb 3 bytes per destination pixel, rows dest_width apart
/// @param pool the drawing threads; null draws on the calling thread
/// @param phase_x how far into map column source_x the first destination
///     column starts, 16.16 parts of the zoom's step, below it
///     (oa/present/scene_grid.hpp's phase); the spans then step from there
/// @param phase_y the same for map row source_y and the first destination row
/// @return false when the map or the pyramid is malformed; the destination
///         is then left partly drawn
[[nodiscard]] bool filter_far_terrain(
    const oa::formats::tnt::Map& map,
    const TerrainPyramid& pyramid,
    int32_t source_x,
    int32_t source_y,
    uint32_t shown_width,
    uint32_t shown_height,
    int32_t dest_width,
    int32_t dest_height,
    float zoom,
    uint8_t* dest_rgb,
    oa::platform::job_pool::Pool* pool,
    uint32_t phase_x = 0,
    uint32_t phase_y = 0
);

// ---------------------------------------------------------------------------
// The far view's units

/// Pixels across and down a unit's dot in the far view, the size of the
/// megamap's square for a unit with no picture.
inline constexpr int32_t far_view_dot_side = 5;

/// Tells whether a screen pixel lies on a unit's dot in the far view: in
/// the square far_view_dot_side pixels a side centred on where the unit
/// shows, as draw_far_view_dots draws it, its frame left out.
///
/// @param dot_x the unit's screen column
/// @param dot_y its screen row
/// @param x the pixel's column
/// @param y its row
/// @return true when the dot covers the pixel
[[nodiscard]] constexpr bool
far_view_dot_covers(int32_t dot_x, int32_t dot_y, int32_t x, int32_t y) noexcept {
    const int32_t left = dot_x - far_view_dot_side / 2;
    const int32_t top = dot_y - far_view_dot_side / 2;
    return x >= left && x < left + far_view_dot_side && y >= top && y < top + far_view_dot_side;
}

/// A unit's dot in the far view: a square of its owner's colour centred on
/// where the unit shows, framed one pixel wide when it is selected.
/// A seat in `player` leaves the square out, so the caller can draw that
/// player's marker in its place before this draw. A framed seat still draws
/// the frame, nine pixels a side, one pixel outside the 7-pixel marker, at
/// the centre the caller gives. A unit outside the picture is not passed as
/// a framed seat.
struct FarViewDot {
    int32_t x{}; ///< the unit's screen column
    int32_t y{}; ///< its screen row
    std::array<uint8_t, 3> colour{};
    bool framed{};
    std::array<uint8_t, 3> frame_colour{};
    /// The owner's seat, 0 to 9. Below 0 keeps the square.
    int player{-1};
};

/// Draws the far view's dots, in order, clipped to the picture.
///
/// A dot whose player is a seat leaves the square out. Its frame, when the
/// dot is selected, is nine pixels, one pixel outside the marker the caller
/// stamped, centred on the dot as given. Any other dot is the square,
/// framed when it is selected.
///
/// @param[in,out] rgb the picture, 3 bytes a pixel, rows `width` apart
/// @param width the picture's width
/// @param height its height
/// @param dots the dots
void draw_far_view_dots(
    uint8_t* rgb, int32_t width, int32_t height, std::span<const FarViewDot> dots
) noexcept;

} // namespace oa::app
