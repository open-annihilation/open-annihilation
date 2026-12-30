// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/polygon.hpp"

#include "drawing_access.hpp"
#include "oa/present/display.hpp"
#include "oa/present/drawing/display.hpp"
#include "oa/present/raster.hpp"

#include <cstdint>

namespace oa::present {

namespace {

// The display's shade table, or null when there is none.
const uint8_t* display_shade_table() noexcept {
    const DisplayContext* display = display_context();
    return display == nullptr ? nullptr : display->shade_table;
}

} // namespace

void draw_range_ring(
    Surface* target, int32_t cx, int32_t cy, int32_t radius, uint8_t color
) noexcept {
    drawing::ring_chords(cx, cy, radius, [&](int32_t x, int32_t y, int32_t u, int32_t v) {
        draw_clipped_line(target, x, y, u, v, color);
    });
}

void draw_dashed_range_ring(
    Surface* target,
    int32_t cx,
    int32_t cy,
    int32_t radius,
    uint8_t color,
    int32_t segments,
    int32_t phase
) noexcept {
    if (segments <= 0)
        return;
    drawing::dashed_ring_chords(
        cx, cy, radius, segments, phase, [&](int32_t x, int32_t y, int32_t u, int32_t v) {
            draw_clipped_line(target, x, y, u, v, color);
        }
    );
}

int32_t fill_polygon(
    Surface* target, const PolygonVertex* vertices, int32_t count, uint8_t color
) noexcept {
    int32_t drawn = 0;
    drawing::with_target(game_drawing, display_context(), target, [&](Surface& surface) {
        drawn = fill_polygon(surface, vertices, count, color);
    });
    return drawn;
}

void fill_shaded_span(int32_t y, PolygonSpanRow& row, Sprite& target, uint8_t color) noexcept {
    fill_shaded_span(y, row, target, color, display_shade_table());
}

int32_t fill_shaded_polygon(
    Sprite& target, const ShadedVertex* vertices, int32_t count, uint8_t color
) noexcept {
    return fill_shaded_polygon(target, vertices, count, color, display_shade_table());
}

} // namespace oa::present
