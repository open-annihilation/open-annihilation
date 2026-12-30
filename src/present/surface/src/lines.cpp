// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/surface/lines.hpp"

#include "oa/present/drawing/indexed.hpp"
#include "oa/present/drawing/lines.hpp"
#include "oa/present/surface/drawing_access.hpp"

#include <cstdint>

namespace oa::present {

void draw_clipped_line(
    Surface& surface, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color
) noexcept {
    if (drawing::clip_line_to_rect(surface.clip, x0, y0, x1, y1) != 0) {
        const auto plane = drawing::plane_of(surface_drawing, surface);
        drawing::fill_line(plane, surface_drawing.band(surface), x0, y0, x1, y1, color);
    }
}

void draw_rect_outline(Surface& surface, const Rect32& rect, uint8_t color) noexcept {
    drawing::for_each_edge(rect, [&](int32_t ax, int32_t ay, int32_t bx, int32_t by) {
        draw_clipped_line(surface, ax, ay, bx, by, color);
    });
}

} // namespace oa::present
