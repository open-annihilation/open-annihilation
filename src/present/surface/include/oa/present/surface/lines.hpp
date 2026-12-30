// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// One-colour lines on a surface, clipped to its clip rectangle and its band.

#include "oa/present/surface.h"

#include <cstdint>

namespace oa::present {

/// Draws a line clipped to the surface's clip rectangle.
///
/// @param[in,out] surface surface to draw on
/// @param x0 start column
/// @param y0 start row
/// @param x1 end column
/// @param y1 end row
/// @param color line colour
void draw_clipped_line(
    Surface& surface, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color
) noexcept;

/// Draws the four edges of a rectangle, each clipped to the surface's clip rectangle.
///
/// @param[in,out] surface surface to draw on
/// @param rect inclusive rectangle
/// @param color edge colour
void draw_rect_outline(Surface& surface, const Rect32& rect, uint8_t color) noexcept;

} // namespace oa::present
