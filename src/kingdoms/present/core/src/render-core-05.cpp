// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed drawing and polygon hit testing.

#include "oa/kingdoms/present/core.hpp"
#include "oa/present/drawing/fnt.hpp"
#include "oa/present/drawing/indexed.hpp"
#include "oa/present/drawing/rings.hpp"
#include "oa/present/drawing/point.hpp"
#include "oa/kingdoms/present/palette.hpp"

namespace oa::kingdoms::present::core {

namespace drawing = oa::present::drawing;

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
        drawing::plane_of(access, surface),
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
    drawing::fill_rect(drawing::plane_of(access, surface), clipped, static_cast<uint8_t>(colour));
    return 1;
}

int32_t render_stroke_rect_edges(
    const PictureAccess& access, PictureSurface& surface, const PictureRect& rect, uint32_t colour
) noexcept {
    drawing::for_each_edge(rect, [&](int32_t x, int32_t y, int32_t u, int32_t v) {
        (void)render_draw_clipped_line(access, surface, {x, y, u, v}, colour);
    });
    return 1;
}

int32_t render_draw_lut_line(
    const PictureAccess& access,
    PictureSurface& surface,
    PictureRect segment,
    int32_t level,
    const palette::Set& tables
) noexcept {
    return drawing::remap_clipped_line(surface.clip, segment, {tables.light, level}, [&] {
        return drawing::plane_of(access, surface);
    });
}

int32_t render_remap_rect_lut(
    const PictureAccess& access,
    PictureSurface& surface,
    const PictureRect* rect,
    int32_t level,
    const palette::Set& tables,
    PicturePoint display_extent,
    std::span<const uint8_t, signed_index_prefix> prefix
) noexcept {
    PictureRect area = rect ? *rect : PictureRect{0, 0, display_extent.x, display_extent.y};
    if (!render_clip_rect(surface, area))
        return 1;
    auto plane = drawing::plane_of(access, surface);
    plane.pitch = plane.width;
    return drawing::shade_rect(plane, area, level, tables.shade, tables.light, prefix);
}

int32_t render_stroke_rect(
    const PictureAccess& access,
    PictureSurface& surface,
    const PictureRect& rect,
    int32_t level,
    const palette::Set& tables
) noexcept {
    drawing::for_each_edge(rect, [&](int32_t x, int32_t y, int32_t u, int32_t v) {
        (void)render_draw_lut_line(access, surface, {x, y, u, v}, level, tables);
    });
    return 1;
}

int32_t render_mask_clipped_rect(
    const PictureAccess& access,
    PictureSurface& surface,
    PictureRect rect,
    const palette::Set& tables
) noexcept {
    if (!render_clip_rect(surface, rect))
        return 0;
    drawing::remap_rect(drawing::plane_of(access, surface), rect, tables.gray);
    return 1;
}

int32_t render_checker_rect(
    const PictureAccess& access,
    PictureSurface& surface,
    PictureRect rect,
    int32_t phase,
    size_t plane_bytes
) noexcept {
    if (!render_clip_rect(surface, rect))
        return 0;
    drawing::clear_checker(
        drawing::plane_of(access, surface), rect, phase, static_cast<int64_t>(plane_bytes)
    );
    return 1;
}

void render_stroke_circle(
    const PictureAccess& access,
    PictureSurface& surface,
    PicturePoint centre,
    int32_t radius,
    uint32_t colour
) noexcept {
    drawing::ring_chords(
        centre.x, centre.y, radius, [&](int32_t x, int32_t y, int32_t u, int32_t v) {
            (void)render_draw_clipped_line(access, surface, {x, y, u, v}, colour);
        }
    );
}

void render_stroke_dashed_circle(
    const PictureAccess& access,
    PictureSurface& surface,
    PicturePoint centre,
    int32_t radius,
    uint32_t colour,
    int32_t segments,
    int32_t phase
) noexcept {
    drawing::dashed_ring_chords(
        centre.x,
        centre.y,
        radius,
        segments,
        phase,
        [&](int32_t x, int32_t y, int32_t u, int32_t v) {
            (void)render_draw_clipped_line(access, surface, {x, y, u, v}, colour);
        }
    );
}

int32_t render_draw_other_lut_line(
    PictureSurface& surface,
    PicturePoint first,
    PicturePoint last,
    int32_t level,
    const palette::Set& tables,
    const PictureAccess& access
) noexcept {
    return drawing::remap_clipped_line(
        surface.clip, PictureRect{first.x, first.y, last.x, last.y}, {tables.alpha, level}, [&] {
            return drawing::plane_of(access, surface);
        }
    );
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

void render_set_text_colours(
    PaletteDisplay& display, int32_t foreground, int32_t background
) noexcept {
    drawing::set_text_colors(display, foreground, background);
}

int32_t render_measure_line(const uint8_t* font, const char* text) noexcept {
    return drawing::measure_text_width(font, text);
}

void render_draw_text(
    const PictureAccess& access,
    const PaletteDisplay& display,
    PictureSurface* target,
    const char* text,
    int32_t x,
    int32_t y,
    int32_t max_width
) noexcept {
    if (!display.font || !text)
        return;
    if (!access.resolve)
        not_implemented("picture font address");
    const auto* font = access.resolve(access.context, display.font);
    if (!font)
        not_implemented("picture font");
    PictureSurface locked{};
    if (!target) {
        if (!lock_display_surface(access, display.cursor, locked))
            return;
        target = &locked;
    }
    drawing::draw_text(access, *target, display, font, text, x, y, max_width, render_measure_line);
    if (target == &locked)
        (void)unlock_display_surface();
}

} // namespace oa::kingdoms::present::core
