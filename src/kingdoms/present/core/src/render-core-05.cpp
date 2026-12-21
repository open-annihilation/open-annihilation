// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed drawing and polygon hit testing.

#include "oa/kingdoms/present/core.hpp"
#include "oa/present/drawing/lines.hpp"
#include "oa/present/drawing/point.hpp"
#include "oa/kingdoms/present/palette.hpp"

namespace oa::kingdoms::present::core {

namespace drawing = oa::present::drawing;

namespace {

constexpr std::string_view k_pending[] = {
    "render_draw_lut_line",        // light table line
    "render_remap_rect_lut",       // shade and light rows spaced by surface width
    "render_stroke_rect",          // light table outline
    "render_mask_clipped_rect",    // gray table remap
    "render_checker_rect",         // phased checker clear
    "render_stroke_circle",        // solid ring on a picture surface
    "render_stroke_dashed_circle", // alternating ring segments
    "render_set_text_colours",     // display foreground and background
    "render_measure_line",         // glyph widths through the first line break
    "render_draw_text",            // width limit and whole-string clip
};

drawing::Plane<uint8_t> plane_of(const PictureAccess& access, const PictureSurface& surface) {
    return {access.pixels(surface), surface.pitch, surface.width, surface.height};
}

} // namespace

void render_draw_point(
    const PictureAccess& access, PictureSurface& surface, int32_t x, int32_t y, uint32_t colour
) noexcept {
    oa::present::drawing::draw_surface_point(
        surface, x, y, static_cast<uint8_t>(colour), [&](const PictureSurface& target) {
            if (!access.resolve)
                not_implemented("picture pixels");
            auto* pixels = access.resolve(access.context, target.pixels);
            if (!pixels)
                not_implemented("picture plane");
            return pixels;
        }
    );
}

int32_t render_clip_line(const PictureSurface& surface, PictureRect& segment) noexcept {
    return drawing::clip_line_to_rect(surface.clip, segment.x1, segment.y1, segment.x2, segment.y2);
}

int32_t render_draw_clipped_line(
    const PictureAccess& access,
    PictureSurface& surface,
    const PictureRect& segment,
    uint32_t colour
) noexcept {
    PictureRect clipped = segment;
    if (!render_clip_line(surface, clipped)) {
        return 0;
    }
    drawing::fill_line(
        plane_of(access, surface),
        drawing::every_row(),
        clipped.x1,
        clipped.y1,
        clipped.x2,
        clipped.y2,
        static_cast<uint8_t>(colour)
    );
    return 1;
}

int32_t render_clip_rect(const PictureSurface& surface, PictureRect& rect) noexcept {
    return drawing::clip_rect(surface.clip, rect, true) ? 1 : 0;
}

int32_t render_fill_clipped_rect(
    const PictureAccess& access, PictureSurface& surface, const PictureRect& rect, uint32_t colour
) noexcept {
    PictureRect clipped = rect;
    if (!render_clip_rect(surface, clipped)) {
        return 0;
    }
    drawing::fill_rect(plane_of(access, surface), clipped, static_cast<uint8_t>(colour));
    return 1;
}

int32_t render_stroke_rect_edges(
    const PictureAccess& access, PictureSurface& surface, const PictureRect& rect, uint32_t colour
) noexcept {
    (void)render_draw_clipped_line(access, surface, {rect.x1, rect.y1, rect.x2, rect.y1}, colour);
    (void)render_draw_clipped_line(access, surface, {rect.x2, rect.y1, rect.x2, rect.y2}, colour);
    (void)render_draw_clipped_line(access, surface, {rect.x1, rect.y2, rect.x2, rect.y2}, colour);
    (void)render_draw_clipped_line(access, surface, {rect.x1, rect.y1, rect.x1, rect.y2}, colour);
    return 1;
}

int32_t render_draw_other_lut_line(
    PictureSurface& surface,
    PicturePoint first,
    PicturePoint last,
    int32_t level,
    const palette::Set& tables,
    const PictureAccess& access
) noexcept {
    PictureRect segment{first.x, first.y, last.x, last.y};
    if (!render_clip_line(surface, segment)) {
        return 0;
    }
    drawing::remap_line(
        plane_of(access, surface),
        segment.x1,
        segment.y1,
        segment.x2,
        segment.y2,
        drawing::TableRow{tables.alpha, level}
    );
    return 1;
}

uint32_t render_read_surface_pixel(
    const PictureSurface& surface, int32_t x, int32_t y, const PictureAccess& access
) noexcept {
    const uint32_t row = static_cast<uint32_t>(surface.pitch) * static_cast<uint32_t>(y);
    const int32_t offset = static_cast<int32_t>(row + static_cast<uint32_t>(x));
    if (!access.resolve) {
        not_implemented("PictureAccess::resolve");
    }
    return access.pixels(surface)[offset];
}

int32_t render_draw_polyline(
    PictureSurface& surface,
    const PicturePoint* points,
    int32_t count,
    uint32_t colour,
    const PictureAccess& access
) noexcept {
    drawing::draw_polyline(points, count, [&](const PicturePoint& a, const PicturePoint& b) {
        (void)render_draw_clipped_line(access, surface, {a.x, a.y, b.x, b.y}, colour);
    });
    return 1;
}

int32_t render_draw_polylines(
    PictureSurface& surface,
    const PicturePoint* points,
    const int32_t* counts,
    int32_t count,
    uint32_t colour,
    const PictureAccess& access
) noexcept {
    for (; count > 0; --count) {
        const PicturePoint* path = points;
        const int32_t drawn = drawing::draw_polyline(
            path, *counts, [&](const PicturePoint& a, const PicturePoint& b) {
                (void)render_draw_clipped_line(access, surface, {a.x, a.y, b.x, b.y}, colour);
            }
        );
        points += drawn + 1;
        ++counts;
    }
    return 1;
}

int32_t render_paint_clipped_rect(
    const PictureAccess& access, PictureSurface& surface, PictureRect rect, uint32_t colour
) noexcept {
    PictureRect clipped = rect;
    if (!render_clip_rect(surface, clipped)) {
        return 0;
    }
    PictureBitmap bitmap{};
    bitmap.pitch = static_cast<uint16_t>(surface.width);
    bitmap.pixels = static_cast<PictureReference>(surface.height);
    render_xor_rect(access, bitmap, clipped, static_cast<uint8_t>(colour));
    return 1;
}

int32_t
render_point_in_polygon(const PicturePoint* points, int32_t count, int32_t x, int32_t y) noexcept {
    constexpr int32_t minimum_vertices = 3;
    if (count < minimum_vertices) {
        return 0;
    }
    int32_t i = 0;
    do {
        const PicturePoint start = points[i];
        ++i;
        const PicturePoint end = points[i % count];
        const auto x0 = static_cast<uint32_t>(start.x);
        const auto y0 = static_cast<uint32_t>(start.y);
        const uint32_t left = (static_cast<uint32_t>(end.y) - y0) * (static_cast<uint32_t>(x) - x0);
        const uint32_t right =
            (static_cast<uint32_t>(y) - y0) * (static_cast<uint32_t>(end.x) - x0);
        if (static_cast<int32_t>(left) <= static_cast<int32_t>(right)) {
            return 0;
        }
    } while (i < count);
    return 1;
}

std::span<const std::string_view> pending_render_core_05() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
