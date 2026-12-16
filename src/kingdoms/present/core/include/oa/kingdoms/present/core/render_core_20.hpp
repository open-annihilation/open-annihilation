// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed picture masks, depth tinting and scaled draws.
#pragma once

#include "oa/kingdoms/present/core/render_core_01.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Reduces an indexed picture by a factor of two using the side's alpha table.
/// A transparent member of a pair leaves the other sample unchanged.
/// @param source picture with at least twice the target width and height
/// @param target destination picture
/// @param access resolves both planes
/// @param alpha 256 rows of 256 blend results
void render_halve_picture(
    const Picture& source,
    const Picture& target,
    const PictureAccess& access,
    std::span<const uint8_t> alpha
);

/// Clears opaque pixels while preserving the transparent index.
/// @param[in,out] picture raw picture whose pixels are cleared in place
/// @param access resolves the pixel plane
void render_clear_nonkey_pixels(Picture& picture, const PictureAccess& access) noexcept;

/// Applies the blue table to opaque pixels at or below a depth limit.
/// @param[in,out] picture raw picture with one depth byte per pixel, or null for no change
/// @param threshold greatest depth to tint, inclusive
/// @param access resolves both planes and the palette table
/// @param display supplies the blue table
void render_remap_picture(
    Picture* picture, uint8_t threshold, const PictureAccess& access, const CursorDisplay& display
) noexcept;

/// Blends a scaled picture and all its children into a clipped surface.
/// @param[in,out] target destination surface, optional if every leaf scales to an empty size
/// @param picture raw indices or a list of children, all drawn blended
/// @param x hotspot column in destination pixels
/// @param y hotspot row in destination pixels
/// @param scale_x destination columns per source column
/// @param scale_y destination rows per source row
/// @param access resolves pictures, pixels and the palette table
/// @param display supplies the alpha table
/// @quirk Clipping moves the first sample to a whole source pixel before stepping in 16.16.
void render_blit_picture_blended(
    PictureSurface* target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    double scale_x,
    double scale_y,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept;

/// Draws a scaled picture, blending only children that request it.
/// @param[in,out] target destination surface, optional if every leaf scales to an empty size
/// @param picture raw indices or a list of children in drawing order
/// @param x hotspot column in destination pixels
/// @param y hotspot row in destination pixels
/// @param scale_x destination columns per source column
/// @param scale_y destination rows per source row
/// @param access resolves pictures, pixels and the palette table
/// @param display supplies the alpha table for blended children
/// @quirk Both scaled draws sample raw indices even when the picture specifies another encoding.
void render_stretch_keyed_sprite(
    PictureSurface* target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    double scale_x,
    double scale_y,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept;

/// Lists the picture operations still awaiting shared drawing support.
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_20() noexcept;

} // namespace oa::kingdoms::present::core
