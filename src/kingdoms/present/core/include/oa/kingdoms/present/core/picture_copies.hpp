// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// 8-bit picture copies and row commands.
#pragma once

#include "oa/kingdoms/present/core/picture_records.hpp"

#include <cstdint>
#include <span>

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

} // namespace oa::kingdoms::present::core
