// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstddef>
#include <cstdint>

namespace oa::present::drawing {

/// Writes the single pixel of a zero-length line within the inclusive clip.
/// @param surface caller's surface dimensions, row stride and clip rectangle
/// @param x column in pixels
/// @param y row in pixels
/// @param colour palette index
/// @param resolve obtains the first row of a visible surface
template <class Surface, class Pixels>
void draw_surface_point(
    const Surface& surface, int32_t x, int32_t y, uint8_t colour, Pixels resolve
) noexcept {
    const auto clip = surface.clip;
    if (x < clip.x1 || y < clip.y1 || x > clip.x2 || y > clip.y2 || x < 0 || y < 0 ||
        x >= surface.width || y >= surface.height)
        return;
    resolve(surface)[static_cast<std::ptrdiff_t>(y) * surface.pitch + x] = colour;
}

} // namespace oa::present::drawing
