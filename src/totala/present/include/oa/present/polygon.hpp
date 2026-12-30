// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Range rings, and the polygon fills of oa/present/surface/polygon.hpp on the
// display: a null target is the locked display surface, and shaded fills read
// the display's shade table.

#include "oa/present/drawing/rings.hpp"
#include "oa/present/surface/polygon.hpp"

#include <cstdint>

namespace oa::present {

// Angular step between range-ring vertices (1/32 turn in 16-bit angle units).
using drawing::range_ring_step;
using drawing::full_turn;

/// Draws a range ring: a 32-segment circle of clipped lines.
///
/// The first chord starts at (cx + radius, cy); vertices come from the
/// 512-sample sine table in 1/32-turn steps.
///
/// @param[in,out] target target surface; null for the locked display surface
/// @param cx centre column
/// @param cy centre row
/// @param radius radius in pixels
/// @param color line colour
void draw_range_ring(
    Surface* target, int32_t cx, int32_t cy, int32_t radius, uint8_t color
) noexcept;

/// Draws a dashed range ring: a circle of chords, only every other chord drawn.
///
/// A chord is drawn when its running index, starting at `phase`, is odd.
///
/// @param[in,out] target target surface; null for the locked display surface
/// @param cx centre column
/// @param cy centre row
/// @param radius radius in pixels
/// @param color line colour
/// @param segments number of chords per turn; non-positive draws nothing
/// @param phase index of the first chord
void draw_dashed_range_ring(
    Surface* target,
    int32_t cx,
    int32_t cy,
    int32_t radius,
    uint8_t color,
    int32_t segments,
    int32_t phase
) noexcept;

/// Fills a convex polygon clipped to the target's clip rectangle.
///
/// @param[in,out] target target surface; null for the locked display surface
/// @param vertices polygon vertices in order around the outline
/// @param count number of vertices
/// @param color fill colour
/// @return 1 when anything was scanned; 0 when the polygon misses the clip
///     rectangle, is flat or the display cannot be locked
int32_t
fill_polygon(Surface* target, const PolygonVertex* vertices, int32_t count, uint8_t color) noexcept;

/// Fills one span row through the display's shade table; nothing is drawn without one.
///
/// @param y sprite row
/// @param[in,out] row span row; clipped in place as fill_depth_span does, the
///     left depth and shade moved along with the left edge
/// @param[in,out] target sprite whose pixels (and depth plane) are written
/// @param color colour remapped by the shade rows
void fill_shaded_span(int32_t y, PolygonSpanRow& row, Sprite& target, uint8_t color) noexcept;

/// Fills a convex Gouraud-shaded depth polygon through the display's shade table.
///
/// @param[in,out] target sprite to draw into; depth tested when it has a depth plane
/// @param vertices polygon vertices with depth and shade row, in order around the outline
/// @param count number of vertices
/// @param color colour remapped by the shade rows
/// @return 1 when the polygon was scanned; 0 when it misses the sprite or is flat
int32_t fill_shaded_polygon(
    Sprite& target, const ShadedVertex* vertices, int32_t count, uint8_t color
) noexcept;

} // namespace oa::present
