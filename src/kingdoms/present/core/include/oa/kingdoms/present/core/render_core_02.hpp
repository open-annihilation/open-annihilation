// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// 8-bit picture copies and row commands.
#pragma once

#include "oa/kingdoms/present/core/picture_records.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Copies a picture clipped to the destination extent.
///
/// @param access resolves the pixel references
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param x destination column
/// @param y destination row
/// @quirk Four pixels move together on every row when the first output address
///     and the clipped width are multiples of four.
void render_copy_rect_clipped(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y
) noexcept;

/// Copies a picture clipped to the destination extent, skipping transparent pixels.
///
/// @param access resolves the pixel references
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param x destination column
/// @param y destination row
/// @param key transparent source colour
void render_copy_rect_keyed(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y,
    uint8_t key
) noexcept;

/// Copies an unclipped rectangle in forward order.
///
/// @param access resolves the pixel references
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param area inclusive source rectangle
/// @param pos destination position in x1 and y1
/// @quirk Each transfer uses the largest of four, two or one pixel that divides the width.
void render_copy_rect_region(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos
) noexcept;

/// Copies an unclipped rectangle, skipping transparent pixels.
///
/// @param access resolves the pixel references
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param area inclusive source rectangle
/// @param pos destination position in x1 and y1
/// @param key transparent source colour
void gui_blit_color_keyed_rect(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos,
    uint8_t key
) noexcept;

/// Copies a square tile in groups of four pixels.
///
/// @param access resolves the pixel references
/// @param[in,out] dst destination surface
/// @param x destination column
/// @param y destination row
/// @param tile packed 32 by 32 tile
void render_copy_tile_block(
    const PictureAccess& access, PictureSurface& dst, int32_t x, int32_t y, const uint8_t* tile
) noexcept;

/// Blends an unclipped rectangle with the destination.
///
/// @param access resolves the pixel references
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param area inclusive source rectangle
/// @param pos destination position in x1 and y1
/// @param key transparent source colour
/// @param table blend rows indexed by source, then destination colour
void render_copy_rect_region_lut(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos,
    uint8_t key,
    const uint8_t* table
) noexcept;

/// Remaps the destination under opaque source pixels.
///
/// @param access resolves the pixel references
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param area inclusive source rectangle
/// @param pos destination position in x1 and y1
/// @param key transparent source colour
/// @param table 256-entry palette remap
void render_process_block_ac464(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos,
    uint8_t key,
    const uint8_t* table
) noexcept;

/// Shades the destination using opaque source pixels.
///
/// @param access resolves the pixel references
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param area inclusive source rectangle
/// @param pos destination position in x1 and y1
/// @param key transparent source colour
/// @param table light table at source colour 79, with earlier rows for lower indices
void render_process_block_ac7d2(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos,
    uint8_t key,
    const uint8_t* table
) noexcept;

/// Draws row commands, copying literal pixels in pairs followed by any odd pixel.
///
/// @param[in,out] dst destination pixels
/// @param pitch destination bytes per row
/// @param pos destination position in x1 and y1
/// @param stream backing bytes starting at the first row length
/// @param area inclusive source rectangle
/// @return false if the starting row is negative or the stream runs out of bytes
/// @quirk The length locates the next row. A run may cross it within the stream.
[[nodiscard]] bool gui_blit_encoded_row_data(
    uint8_t* dst,
    int32_t pitch,
    const PictureRect& pos,
    std::span<const uint8_t> stream,
    const PictureRect& area
) noexcept;

/// Draws row commands with remapped source colours.
///
/// @param[in,out] dst destination pixels
/// @param pitch destination bytes per row
/// @param pos destination position in x1 and y1
/// @param stream backing bytes starting at the first row length
/// @param area inclusive source rectangle
/// @param table 256-entry palette remap
/// @return false if the starting row is negative or the stream runs out of bytes
/// @quirk The length locates the next row. A run may cross it within the stream.
[[nodiscard]] bool render_expand_row_table(
    uint8_t* dst,
    int32_t pitch,
    const PictureRect& pos,
    std::span<const uint8_t> stream,
    const PictureRect& area,
    const uint8_t* table
) noexcept;

/// Blends row commands into the destination.
///
/// @param[in,out] dst destination pixels
/// @param pitch destination bytes per row
/// @param pos destination position in x1 and y1
/// @param stream backing bytes starting at the first row length
/// @param area inclusive source rectangle
/// @param table blend rows indexed by source, then destination colour
/// @return false if the starting row is negative or the stream runs out of bytes
/// @quirk The length locates the next row. A run may cross it within the stream.
[[nodiscard]] bool render_expand_row_runs(
    uint8_t* dst,
    int32_t pitch,
    const PictureRect& pos,
    std::span<const uint8_t> stream,
    const PictureRect& area,
    const uint8_t* table
) noexcept;

/// Shades destination pixels with the light levels in the row commands.
///
/// @param[in,out] dst destination pixels
/// @param pitch destination bytes per row
/// @param pos destination position in x1 and y1
/// @param stream backing bytes starting at the first row length
/// @param area inclusive source rectangle
/// @param table light table at source colour 79, with earlier rows for lower indices
/// @return false if the starting row is negative or the stream runs out of bytes
/// @quirk The length locates the next row. A run may cross it within the stream.
[[nodiscard]] bool render_process_block_ac65f(
    uint8_t* dst,
    int32_t pitch,
    const PictureRect& pos,
    std::span<const uint8_t> stream,
    const PictureRect& area,
    const uint8_t* table
) noexcept;

/// Clips both line endpoints to the surface extent.
///
/// @param width extent width in pixels
/// @param height extent height in rows
/// @param[in,out] x0 start column
/// @param[in,out] y0 start row
/// @param[in,out] x1 end column
/// @param[in,out] y1 end row
/// @return 0 when nothing remains, non-zero otherwise
[[nodiscard]] int32_t render_clip_line_bounds(
    int32_t width, int32_t height, int32_t& x0, int32_t& y0, int32_t& x1, int32_t& y1
) noexcept;

/// Fills a line on an 8-bit surface, clipped to the surface extent.
///
/// @param access resolves the pixel references
/// @param[in,out] surface destination surface
/// @param x0 start column
/// @param y0 start row
/// @param x1 end column
/// @param y1 end row
/// @param colour palette index
void render_draw_line_span(
    const PictureAccess& access,
    PictureSurface& surface,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    uint8_t colour
) noexcept;

/// Remaps a line on an 8-bit surface through one row of a table.
///
/// @param access resolves the pixel references
/// @param[in,out] surface destination surface
/// @param x0 start column
/// @param y0 start row
/// @param x1 end column
/// @param y1 end row
/// @param row table row (256 bytes each)
/// @param table remap table
void render_draw_line_span_lut(
    const PictureAccess& access,
    PictureSurface& surface,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    int32_t row,
    const uint8_t* table
) noexcept;

/// Clips and XORs a line on an 8-bit bitmap.
///
/// @param access resolves the pixel references
/// @param bitmap destination bitmap (16-bit stride and first row)
/// @param width clip extent width in pixels
/// @param height clip extent height in rows
/// @param x0 start column
/// @param y0 start row
/// @param x1 end column
/// @param y1 end row
/// @param value XOR mask
void render_xor_line_span(
    const PictureAccess& access,
    const PictureBitmap& bitmap,
    int32_t width,
    int32_t height,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    uint8_t value
) noexcept;

/// Clips a segment held as a rectangle to 16-bit extents.
///
/// @param width extent width in pixels
/// @param height extent height in rows
/// @param[in,out] segment start (x1, y1) and end (x2, y2)
/// @return 0 when nothing remains, non-zero otherwise
[[nodiscard]] int32_t
util_clip_rect(uint16_t width, uint16_t height, PictureRect& segment) noexcept;

/// Draws all four outline edges of an inclusive rectangle.
///
/// @param access resolves the pixel references
/// @param[in,out] surface destination surface
/// @param rect inclusive rectangle
/// @param colour palette index
void render_draw_rect_outline(
    const PictureAccess& access, PictureSurface& surface, const PictureRect& rect, uint8_t colour
) noexcept;

/// XORs the edges of an inclusive rectangle, each corner counted once.
///
/// @param access resolves the pixel references
/// @param bitmap destination bitmap (16-bit stride and first row)
/// @param width clip extent width in pixels
/// @param height clip extent height in rows
/// @param rect inclusive rectangle
/// @param value XOR mask
void render_xor_rect_outline(
    const PictureAccess& access,
    const PictureBitmap& bitmap,
    int32_t width,
    int32_t height,
    const PictureRect& rect,
    uint8_t value
) noexcept;

/// Fills an inclusive 8-bit rectangle.
///
/// @param access resolves the pixel references
/// @param[in,out] surface destination surface
/// @param rect inclusive rectangle inside the surface
/// @param colour palette index
void render_fill_rect(
    const PictureAccess& access, PictureSurface& surface, const PictureRect& rect, uint8_t colour
) noexcept;

/// XORs an inclusive rectangle on an 8-bit bitmap.
///
/// @param access resolves the pixel references
/// @param bitmap destination bitmap (16-bit stride and first row)
/// @param rect inclusive rectangle; not clipped
/// @param value XOR mask
void render_xor_rect(
    const PictureAccess& access, const PictureBitmap& bitmap, const PictureRect& rect, uint8_t value
) noexcept;

/// Remaps rows from right to left through a 256-byte table.
///
/// @param[in,out] first first pixel of the block
/// @param pitch bytes between rows
/// @param width row width in pixels; non-positive does nothing
/// @param height number of rows; non-positive does nothing
/// @param table 256-byte remap table
void render_apply_lut_rows(
    uint8_t* first, int32_t pitch, int32_t width, int32_t height, const uint8_t* table
) noexcept;

/// Lists the display and raster operations still awaiting shared access.
///
/// @return the pending names, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_02() noexcept;

} // namespace oa::kingdoms::present::core
