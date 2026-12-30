// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Surfaces described, clipped and viewed from sprites, over the caller's
// records (access.hpp).
#pragma once

#include "oa/present/drawing/access.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace oa::present::drawing {

/// Resets the clip rectangle to the whole surface.
///
/// @param access the caller's record access
/// @param[in,out] surface surface whose clip becomes (0, 0)-(width - 1, height - 1)
template <typename Access>
void reset_clip(const Access& access, typename Access::Surface& surface) noexcept {
    access.set_clip(
        surface, typename Access::Rect{0, 0, access.width(surface) - 1, access.height(surface) - 1}
    );
}

/// Returns the surface clip rectangle.
///
/// @param access the caller's record access
/// @param surface surface to read
/// @return the inclusive clip rectangle
template <typename Access>
[[nodiscard]] typename Access::Rect
surface_clip(const Access& access, const typename Access::Surface& surface) noexcept {
    return access.clip(surface);
}

/// Replaces the surface clip rectangle.
///
/// @param access the caller's record access
/// @param[in,out] surface surface to update
/// @param clip inclusive clip rectangle; not checked against the surface
template <typename Access>
void set_surface_clip(
    const Access& access, typename Access::Surface& surface, const typename Access::Rect& clip
) noexcept {
    access.set_clip(surface, clip);
}

/// Describes caller-owned pixels as a memory surface with a full clip rectangle.
///
/// The origin is cleared and the record's own memory-surface fields are set
/// by the access; then the clip becomes the whole surface.
///
/// @param access the caller's record access
/// @param[in,out] surface surface to initialise
/// @param width width in pixels
/// @param height height in rows
/// @param pitch bytes per row
/// @param pixels first row; owned by the caller
template <typename Access>
void init_surface(
    const Access& access,
    typename Access::Surface& surface,
    int32_t width,
    int32_t height,
    int32_t pitch,
    typename Access::Pixel* pixels
) noexcept {
    access.describe(surface, width, height, pitch, pixels, 0, 0);
    reset_clip(access, surface);
}

/// Allocates and describes a tightly packed memory surface.
/// @param access the caller's record access
/// @param width columns in pixels
/// @param height rows in pixels
/// @param allocate receives a pixel count and returns a surface pointer and its pixels
/// @return the surface with zero origin and the entire clip, or null on allocation failure
template <class Access, class Allocate>
[[nodiscard]] typename Access::Surface*
create_surface(const Access& access, int32_t width, int32_t height, Allocate allocate) {
    const auto w = static_cast<std::size_t>(std::max(width, 0));
    const auto h = static_cast<std::size_t>(std::max(height, 0));
    if (h && w > std::numeric_limits<std::size_t>::max() / h)
        return nullptr;
    auto [surface, pixels] = allocate(w * h);
    if (surface)
        init_surface(access, *surface, width, height, width, pixels);
    return surface;
}

/// Views a raw sprite's pixels as a memory surface whose origin is the sprite hotspot.
///
/// The pitch is the sprite width in pixels times the pixel size.
///
/// @param access the caller's record access
/// @param[in,out] surface surface to initialise
/// @param sprite raw sprite whose data holds its pixels
template <typename Access>
void surface_from_sprite(
    const Access& access, typename Access::Surface& surface, const typename Access::Sprite& sprite
) noexcept {
    const int32_t width = access.width(sprite);
    access.describe(
        surface,
        width,
        access.height(sprite),
        width * static_cast<int32_t>(sizeof(typename Access::Pixel)),
        access.pixels(sprite),
        access.origin_x(sprite),
        access.origin_y(sprite)
    );
    reset_clip(access, surface);
}

/// Shrinks a source/destination rectangle pair so the destination fits a clip rectangle.
///
/// Each destination edge outside the clip moves in, and the matching source
/// edge moves by the same amount, in the order left, right, top, bottom. The
/// result may be empty; it is not checked.
///
/// @param[in,out] src source rectangle
/// @param[in,out] dst destination rectangle, same size as `src`
/// @param clip inclusive clip rectangle
template <typename Rect>
void trim_to_clip(Rect& src, Rect& dst, const Rect& clip) noexcept {
    int32_t delta = dst.x1 - clip.x1;
    if (delta < 0) {
        src.x1 -= delta;
        dst.x1 -= delta;
    }
    delta = dst.x2 - clip.x2;
    if (delta > 0) {
        src.x2 -= delta;
        dst.x2 -= delta;
    }
    delta = dst.y1 - clip.y1;
    if (delta < 0) {
        src.y1 -= delta;
        dst.y1 -= delta;
    }
    delta = dst.y2 - clip.y2;
    if (delta > 0) {
        src.y2 -= delta;
        dst.y2 -= delta;
    }
}

/// Shrinks a source/destination rectangle pair so the destination fits a surface's clip and band.
///
/// trim_to_clip with the surface's clip rectangle, then the destination's
/// rows outside the surface's band go as well, with the matching source
/// rows. A record with no band keeps every row.
///
/// @param access the caller's record access
/// @param[in,out] src source rectangle
/// @param[in,out] dst destination rectangle, same size as `src`
/// @param surface surface whose clip and band the destination must fit
template <typename Access>
void trim_to_surface(
    const Access& access,
    typename Access::Rect& src,
    typename Access::Rect& dst,
    const typename Access::Surface& surface
) noexcept {
    trim_to_clip(src, dst, access.clip(surface));
    const Rows band = access.band(surface);
    if (dst.y1 < band.first) {
        src.y1 += band.first - dst.y1;
        dst.y1 = band.first;
    }
    if (dst.y2 >= band.end) {
        src.y2 -= dst.y2 - (band.end - 1);
        dst.y2 = band.end - 1;
    }
}

} // namespace oa::present::drawing
