// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drawing and sampling indexed pictures.
#pragma once

#include "oa/kingdoms/present/core/picture_records.hpp"

#include <span>

namespace oa::kingdoms::present::palette {
struct Set;
}

namespace oa::kingdoms::present::core {

struct PaletteDisplay;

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

/// Number of bytes reached by negative signed palette indices.
inline constexpr size_t signed_index_prefix = 128;

/// Remaps the visible part of a segment through a light row.
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param segment first and last pixels
/// @param level row of the light table
/// @param tables display palette with a light table
/// @return 1 if visible, 0 otherwise
[[nodiscard]] int32_t render_draw_lut_line(
    const PictureAccess& access,
    PictureSurface& surface,
    PictureRect segment,
    int32_t level,
    const palette::Set& tables
) noexcept;

/// Shades or lights a rectangle with one surface width between rows.
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param rect inclusive pixel bounds, or null for the display extent
/// @param level shade for negative levels, light otherwise
/// @param tables display palette
/// @param display_extent display width and height in pixels
/// @param prefix last 128 bytes before the selected table for negative indices in row zero
/// @return 0 for a missing table on a visible area, 1 otherwise
[[nodiscard]] int32_t render_remap_rect_lut(
    const PictureAccess& access,
    PictureSurface& surface,
    const PictureRect* rect,
    int32_t level,
    const palette::Set& tables,
    PicturePoint display_extent,
    std::span<const uint8_t, signed_index_prefix> prefix
) noexcept;

/// Remaps four clipped edges through the light table, visiting corners twice.
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param rect inclusive pixel rectangle
/// @param level row of the light table
/// @param tables display palette with a light table
/// @return 1 even if no edge is visible
[[nodiscard]] int32_t render_stroke_rect(
    const PictureAccess& access,
    PictureSurface& surface,
    const PictureRect& rect,
    int32_t level,
    const palette::Set& tables
) noexcept;

/// Remaps a clipped rectangle through the gray table.
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param rect inclusive pixel rectangle
/// @param tables display palette with a gray table
/// @return 1 if visible, 0 otherwise
[[nodiscard]] int32_t render_mask_clipped_rect(
    const PictureAccess& access,
    PictureSurface& surface,
    PictureRect rect,
    const palette::Set& tables
) noexcept;

/// Clears alternate pixels through the final four-byte group.
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param rect inclusive pixel rectangle
/// @param phase even clears even sums of column and row
/// @param plane_bytes writable bytes including any padding after the last row
/// @return 1 if visible, 0 otherwise
[[nodiscard]] int32_t render_checker_rect(
    const PictureAccess& access,
    PictureSurface& surface,
    PictureRect rect,
    int32_t phase,
    size_t plane_bytes
) noexcept;

/// Draws a circle in 32 clipped chords.
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param centre centre in pixels
/// @param radius radius in pixels
/// @param colour low byte is the palette index
void render_stroke_circle(
    const PictureAccess& access,
    PictureSurface& surface,
    PicturePoint centre,
    int32_t radius,
    uint32_t colour
) noexcept;

/// Draws the odd chords of a circle, counting from the given phase.
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param centre centre in pixels
/// @param radius radius in pixels
/// @param colour low byte is the palette index
/// @param segments signed divisor of a turn, with a nonzero whole step
/// @param phase number of the first chord
void render_stroke_dashed_circle(
    const PictureAccess& access,
    PictureSurface& surface,
    PicturePoint centre,
    int32_t radius,
    uint32_t colour,
    int32_t segments,
    int32_t phase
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

/// Changes the colours used for the set and clear bits of a glyph.
/// @param[in,out] display current text settings
/// @param foreground palette index for set bits, or -1 to keep it
/// @param background palette index for clear bits, or -1 to keep it
void render_set_text_colours(
    PaletteDisplay& display, int32_t foreground, int32_t background
) noexcept;

/// Measures a line through the last character before a newline.
/// @param font FNT bytes
/// @param text zero-terminated character codes
/// @return width in pixels, zero for a null font or text
[[nodiscard]] int32_t render_measure_line(const uint8_t* font, const char* text) noexcept;

/// Draws a fitted line only if its whole box lies inside the inclusive clip.
/// @param access resolves the font, the active surface and its pixels
/// @param display selected font, colours and draw target
/// @param[in,out] target destination picture, or null for the active surface
/// @param text zero-terminated character codes
/// @param x first column in pixels
/// @param y baseline row in pixels
/// @param max_width pixel width limit, or -1 for no limit
void render_draw_text(
    const PictureAccess& access,
    const PaletteDisplay& display,
    PictureSurface* target,
    const char* text,
    int32_t x,
    int32_t y,
    int32_t max_width
) noexcept;

} // namespace oa::kingdoms::present::core
