// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drawing and sampling indexed pictures.
#pragma once

#include "oa/kingdoms/present/core/picture_records.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::present::palette {
struct Set;
}

namespace oa::kingdoms::present::core {

#pragma pack(push, 1)

/// A vertex in surface pixels.
struct PicturePoint {
    int32_t x{};
    int32_t y{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(PicturePoint, 8);
OA_ASSERT_OFFSET(PicturePoint, x, 0);
OA_ASSERT_OFFSET(PicturePoint, y, 4);

/// Marks one pixel within the inclusive surface clip.
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param x column in pixels
/// @param y row in pixels
/// @param colour low byte is the palette index
void render_draw_point(
    const PictureAccess& access, PictureSurface& surface, int32_t x, int32_t y, uint32_t colour
) noexcept;

/// Clips a segment, held as a rectangle {x1, y1, x2, y2}, to the
/// surface's inclusive clip.
///
/// @param surface destination picture (its clip is used)
/// @param[in,out] segment start (x1, y1) and end (x2, y2) in pixels
/// @return 1 when the segment is drawable, 0 when it lies outside
[[nodiscard]] int32_t
render_clip_line(const PictureSurface& surface, PictureRect& segment) noexcept;

/// Draws the visible part of a segment, held as a rectangle {x1, y1, x2, y2},
/// in the low colour byte.
///
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param segment start (x1, y1) and end (x2, y2) in pixels
/// @param colour low byte is the palette index
/// @return 1 if visible, 0 if clipped away
[[nodiscard]] int32_t render_draw_clipped_line(
    const PictureAccess& access,
    PictureSurface& surface,
    const PictureRect& segment,
    uint32_t colour
) noexcept;

/// Clamps a rectangle to the surface's inclusive clip.
///
/// @param surface destination picture (its clip is used)
/// @param[in,out] rect rectangle to clamp; a right edge of -1 is rejected
/// @return 1 when a non-empty rectangle remains, 0 otherwise
[[nodiscard]] int32_t render_clip_rect(const PictureSurface& surface, PictureRect& rect) noexcept;

/// Fills the visible part of a rectangle.
///
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param rect inclusive rectangle (clipped on a copy)
/// @param colour low byte is the palette index
/// @return 1 for a visible rectangle, 0 otherwise
[[nodiscard]] int32_t render_fill_clipped_rect(
    const PictureAccess& access, PictureSurface& surface, const PictureRect& rect, uint32_t colour
) noexcept;

/// Draws the four edges of a rectangle, each clipped.
///
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param rect inclusive rectangle
/// @param colour low byte is the palette index
/// @return 1
[[nodiscard]] int32_t render_stroke_rect_edges(
    const PictureAccess& access, PictureSurface& surface, const PictureRect& rect, uint32_t colour
) noexcept;

/// Remaps a clipped line through the display's alpha table.
///
/// @param[in,out] surface indexed drawing target
/// @param first start in pixels
/// @param last end in pixels
/// @param level row of the alpha table
/// @param tables current display palette
/// @param access resolves the pixel plane
/// @return 1 if the line was drawn, 0 if clipped away
[[nodiscard]] int32_t render_draw_other_lut_line(
    PictureSurface& surface,
    PicturePoint first,
    PicturePoint last,
    int32_t level,
    const palette::Set& tables,
    const PictureAccess& access
) noexcept;

/// Reads one palette index without applying the clip.
///
/// @param surface indexed surface with the sample in its backing storage
/// @param x column in pixels
/// @param y row in pixels
/// @param access resolves the first row
/// @return the unsigned byte at the signed pitch and column displacement
[[nodiscard]] uint32_t render_read_surface_pixel(
    const PictureSurface& surface, int32_t x, int32_t y, const PictureAccess& access
) noexcept;

/// Draws each edge of an open path in order.
///
/// @param[in,out] surface indexed drawing target
/// @param points consecutive vertices in pixels
/// @param count number of vertices
/// @param colour line colour passed to each edge
/// @param access resolves the pixel plane
/// @return 1 even if no edge is visible
[[nodiscard]] int32_t render_draw_polyline(
    PictureSurface& surface,
    const PicturePoint* points,
    int32_t count,
    uint32_t colour,
    const PictureAccess& access
) noexcept;

/// Draws consecutive open paths without joining them.
///
/// @param[in,out] surface indexed drawing target
/// @param points vertices of all paths in pixels
/// @param counts vertex count of each path
/// @param count number of paths
/// @param colour line colour passed to each edge
/// @param access resolves the pixel plane
/// @return 1 even if no path is drawn
/// @quirk A path with no edges still advances by one vertex.
[[nodiscard]] int32_t render_draw_polylines(
    PictureSurface& surface,
    const PicturePoint* points,
    const int32_t* counts,
    int32_t count,
    uint32_t colour,
    const PictureAccess& access
) noexcept;

/// XORs a colour into the visible part of a rectangle.
///
/// @param[in,out] surface drawing target with a pitched bitmap prefix
/// @param rect inclusive pixel bounds, clipped on a copy
/// @param colour mask passed to the bitmap draw
/// @param access resolves the pixel plane
/// @return 1 for a visible rectangle, 0 otherwise
[[nodiscard]] int32_t render_paint_clipped_rect(
    const PictureAccess& access, PictureSurface& surface, PictureRect rect, uint32_t colour
) noexcept;

/// Tests whether a point lies strictly to the right of every directed
/// edge in Cartesian coordinates, including the closing edge.
///
/// @param points polygon vertices in pixels
/// @param count number of vertices
/// @param x column in pixels
/// @param y row in pixels
/// @return 1 if all edges pass and there are at least three vertices, 0 otherwise
/// @quirk Each product wraps to 32 bits before the signed comparison.
[[nodiscard]] int32_t
render_point_in_polygon(const PicturePoint* points, int32_t count, int32_t x, int32_t y) noexcept;

/// Lines, rectangles, and a point-in-polygon test.
///
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_05() noexcept;

} // namespace oa::kingdoms::present::core
