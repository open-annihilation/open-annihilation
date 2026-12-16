// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed drawing and polygon hit testing.

#include "oa/kingdoms/present/core.hpp"
#include "oa/present/drawing/point.hpp"
#include "oa/kingdoms/present/palette.hpp"

namespace oa::kingdoms::present::core {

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

namespace {

constexpr std::string_view k_pending[] = {
    "render_draw_clipped_line",    // solid line with a visible-edge result
    "render_clip_line",            // endpoint clipping on a picture surface
    "render_draw_lut_line",        // light table line
    "render_remap_rect_lut",       // shade and light rows spaced by surface width
    "render_clip_rect",            // inclusive clip with an absent right edge
    "render_fill_clipped_rect",    // solid byte fill
    "render_stroke_rect",          // light table outline
    "render_stroke_rect_edges",    // solid outline
    "render_mask_clipped_rect",    // gray table remap
    "render_checker_rect",         // phased checker clear
    "render_stroke_circle",        // solid ring on a picture surface
    "render_stroke_dashed_circle", // alternating ring segments
    "render_set_text_colours",     // display foreground and background
    "render_measure_line",         // glyph widths through the first line break
    "render_draw_text",            // width limit and whole-string clip
};

/// Requires a drawing operation only when the draw reaches it.
template <typename Operation>
Operation required(Operation operation, const char* name) noexcept {
    if (!operation) {
        not_implemented(name);
    }
    return operation;
}

/// Counts the edges of an open path with a signed, wrapping vertex count.
int32_t edge_count(int32_t vertices) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(vertices) - 1u);
}

/// Draws the edge at the current vertex, even when both ends coincide.
void draw_edge(
    PictureSurface& surface,
    const PicturePoint* points,
    uint32_t colour,
    const PictureRasterHooks& hooks
) noexcept {
    required(hooks.draw_clipped_line, "render_draw_clipped_line")(
        hooks.context, surface, points[0], points[1], colour
    );
}

} // namespace

int32_t render_draw_other_lut_line(
    PictureSurface& surface,
    PicturePoint first,
    PicturePoint last,
    int32_t level,
    const palette::Set& tables,
    const PictureRasterHooks& hooks
) noexcept {
    if (!required(hooks.clip_line, "render_clip_line")(hooks.context, surface, first, last)) {
        return 0;
    }
    required(hooks.remap_line, "render_draw_line_span_lut")(
        hooks.context, surface, first, last, level, tables.alpha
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
    const PictureRasterHooks& hooks
) noexcept {
    for (int32_t left = edge_count(count); left > 0; --left) {
        draw_edge(surface, points, colour, hooks);
        ++points;
    }
    return 1;
}

int32_t render_draw_polylines(
    PictureSurface& surface,
    const PicturePoint* points,
    const int32_t* counts,
    int32_t count,
    uint32_t colour,
    const PictureRasterHooks& hooks
) noexcept {
    for (; count > 0; --count) {
        for (int32_t i = 0; i < edge_count(*counts); ++i) {
            draw_edge(surface, points, colour, hooks);
            ++points;
        }
        ++points;
        ++counts;
    }
    return 1;
}

int32_t render_paint_clipped_rect(
    PictureSurface& surface, PictureRect rect, uint32_t colour, const PictureRasterHooks& hooks
) noexcept {
    if (!required(hooks.clip_rect, "render_clip_rect")(hooks.context, surface, rect)) {
        return 0;
    }
    required(hooks.xor_rect, "render_xor_rect")(hooks.context, surface, rect, colour);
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
