// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Rectangle copies between surfaces, over the caller's records
// (access.hpp). Rectangles are inclusive. The pixel is the access's: these
// copies move whole pixels of any width.
#pragma once

#include "oa/present/drawing/access.hpp"

#include <cstdint>

namespace oa::present::drawing {

/// One plane of pixels: the first row and the bytes from one row to the next.
template <typename Pixel>
struct Plane {
    Pixel* pixels{};  ///< the first row
    int32_t pitch{};  ///< bytes from one row to the next
    int32_t width{};  ///< pixels in a row
    int32_t height{}; ///< rows
};

/// Returns a surface's plane.
///
/// @param access the caller's record access
/// @param surface surface to read
/// @return its pixels, pitch, width and height
template <typename Access>
[[nodiscard]] Plane<typename Access::Pixel>
plane_of(const Access& access, const typename Access::Surface& surface) noexcept {
    return {
        access.pixels(surface), access.pitch(surface), access.width(surface), access.height(surface)
    };
}

/// Returns a raw sprite's plane: its pixels, one sprite width to a row.
///
/// @param access the caller's record access
/// @param sprite raw sprite to read
/// @return its pixels, pitch, width and height
template <typename Access>
[[nodiscard]] Plane<typename Access::Pixel>
sprite_plane(const Access& access, const typename Access::Sprite& sprite) noexcept {
    const int32_t width = access.width(sprite);
    return {
        access.pixels(sprite),
        width * static_cast<int32_t>(sizeof(typename Access::Pixel)),
        width,
        access.height(sprite)
    };
}

/// Clips a copy of all of a plane to a position of another, and hands each
/// row that remains to `row`.
///
/// A position past the destination's far edge, or a source wholly before
/// its near edge, copies nothing.
///
/// @param dst destination plane
/// @param src source plane
/// @param x destination column of the source's first pixel; may be negative
/// @param y destination row of the source's first row; may be negative
/// @param row called as `row(out, in, width)` for each row, top first: it
///     writes `width` destination pixels at `out` from the source pixels at `in`
template <typename Dst, typename Src, typename Row>
void copy_plane_rows(
    const Plane<Dst>& dst, const Plane<Src>& src, int32_t x, int32_t y, Row row
) noexcept {
    int32_t dst_width = dst.width;
    int32_t dst_height = dst.height;
    if (x >= dst_width || y >= dst_height) {
        return;
    }
    int32_t width = src.width;
    int32_t height = src.height;
    if (-x >= width || -y >= height) {
        return;
    }
    const Src* in = src.pixels;
    Dst* out = dst.pixels;
    if (x < 0) {
        width += x;
        in -= x;
    } else {
        dst_width -= x;
        out += x;
    }
    if (dst_width < width) {
        width = dst_width;
    }
    if (y < 0) {
        height += y;
        in = step_bytes(in, static_cast<std::ptrdiff_t>(-y) * src.pitch);
    } else {
        dst_height -= y;
        out = step_bytes(out, static_cast<std::ptrdiff_t>(y) * dst.pitch);
    }
    if (dst_height < height) {
        height = dst_height;
    }
    if (width <= 0 || height <= 0) {
        return;
    }
    for (int32_t i = 0; i < height;
         ++i, in = step_bytes(in, src.pitch), out = step_bytes(out, dst.pitch)) {
        row(out, in, width);
    }
}

/// Copies all of a plane to a position of another, clipped to the destination extent.
///
/// A position past the destination's far edge, or a source wholly before
/// its near edge, copies nothing.
///
/// @param dst destination plane
/// @param src source plane
/// @param x destination column of the source's first pixel; may be negative
/// @param y destination row of the source's first row; may be negative
/// @param put writes one destination pixel from a source pixel; the two
///     planes may hold pixels of different types
template <typename Dst, typename Src, typename Put>
void copy_plane_clipped(
    const Plane<Dst>& dst, const Plane<Src>& src, int32_t x, int32_t y, Put put
) noexcept {
    copy_plane_rows(dst, src, x, y, [&put](Dst* out, const Src* in, int32_t width) {
        for (int32_t i = 0; i < width; ++i) {
            put(out + i, in[i]);
        }
    });
}

/// Passes each pixel of an inclusive source rectangle to `put` with the
/// destination pixel it lands on, without clipping.
///
/// An empty rectangle copies nothing.
///
/// @param dst destination plane
/// @param src source plane
/// @param src_rect inclusive source rectangle
/// @param dst_pos destination; only its top-left corner (x1, y1) is used
/// @param put writes one destination pixel from a source pixel
template <typename Pixel, typename Rect, typename Put>
void copy_plane_rect(
    const Plane<Pixel>& dst,
    const Plane<Pixel>& src,
    const Rect& src_rect,
    const Rect& dst_pos,
    Put put
) noexcept {
    const int32_t width = src_rect.x2 - src_rect.x1 + 1;
    int32_t rows = src_rect.y2 - src_rect.y1 + 1;
    if (width <= 0 || rows <= 0) {
        return;
    }
    const Pixel* in = pixel_at<const Pixel>(src.pixels, src.pitch, src_rect.x1, src_rect.y1);
    Pixel* out = pixel_at(dst.pixels, dst.pitch, dst_pos.x1, dst_pos.y1);
    do {
        for (int32_t i = 0; i < width; ++i) {
            put(out + i, in[i]);
        }
        in = step_bytes(in, src.pitch);
        out = step_bytes(out, dst.pitch);
    } while (--rows != 0);
}

/// Copies all of a surface to a position of another, clipped to the destination extent.
///
/// The destination clip rectangle, its band and both origins are ignored.
///
/// @param access the caller's record access
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param x destination column of the source's first pixel; may be negative
/// @param y destination row of the source's first row; may be negative
template <typename Access>
void copy_surface_clipped(
    const Access& access,
    typename Access::Surface& dst,
    const typename Access::Surface& src,
    int32_t x,
    int32_t y
) noexcept {
    using Pixel = typename Access::Pixel;
    copy_plane_clipped(
        plane_of(access, dst), plane_of(access, src), x, y, [](Pixel* out, Pixel value) {
            *out = value;
        }
    );
}

/// Copies all of a surface to a position of another, skipping key pixels.
///
/// Clipped to the destination extent as copy_surface_clipped is.
///
/// @param access the caller's record access
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param x destination column of the source's first pixel; may be negative
/// @param y destination row of the source's first row; may be negative
/// @param key transparent source pixel
template <typename Access>
void copy_surface_keyed(
    const Access& access,
    typename Access::Surface& dst,
    const typename Access::Surface& src,
    int32_t x,
    int32_t y,
    typename Access::Pixel key
) noexcept {
    using Pixel = typename Access::Pixel;
    copy_plane_clipped(
        plane_of(access, dst), plane_of(access, src), x, y, [key](Pixel* out, Pixel value) {
            if (value != key) {
                *out = value;
            }
        }
    );
}

/// Copies a source rectangle to a destination position without clipping.
///
/// @param access the caller's record access
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param src_rect inclusive source rectangle; an empty one copies nothing
/// @param dst_pos destination; only its top-left corner (x1, y1) is used
template <typename Access>
void copy_rect(
    const Access& access,
    typename Access::Surface& dst,
    const typename Access::Surface& src,
    const typename Access::Rect& src_rect,
    const typename Access::Rect& dst_pos
) noexcept {
    using Pixel = typename Access::Pixel;
    copy_plane_rect(
        plane_of(access, dst),
        plane_of(access, src),
        src_rect,
        dst_pos,
        [](Pixel* out, Pixel value) { *out = value; }
    );
}

/// Copies a source rectangle to a destination position without clipping, skipping key pixels.
///
/// @param access the caller's record access
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param src_rect inclusive source rectangle; an empty one copies nothing
/// @param dst_pos destination; only its top-left corner (x1, y1) is used
/// @param key transparent source pixel
template <typename Access>
void copy_rect_keyed(
    const Access& access,
    typename Access::Surface& dst,
    const typename Access::Surface& src,
    const typename Access::Rect& src_rect,
    const typename Access::Rect& dst_pos,
    typename Access::Pixel key
) noexcept {
    using Pixel = typename Access::Pixel;
    copy_plane_rect(
        plane_of(access, dst),
        plane_of(access, src),
        src_rect,
        dst_pos,
        [key](Pixel* out, Pixel value) {
            if (value != key) {
                *out = value;
            }
        }
    );
}

/// Copies a source rectangle as copy_rect does: the surface-to-surface
/// rectangle copy a caller names when both surfaces are its own.
///
/// @param access the caller's record access
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param src_rect inclusive source rectangle
/// @param dst_pos destination; only its top-left corner is used
template <typename Access>
void blit_rect(
    const Access& access,
    typename Access::Surface& dst,
    const typename Access::Surface& src,
    const typename Access::Rect& src_rect,
    const typename Access::Rect& dst_pos
) noexcept {
    copy_rect(access, dst, src, src_rect, dst_pos);
}

/// Copies a square tile of packed pixels to a surface position without clipping.
///
/// @param access the caller's record access
/// @param[in,out] dst destination surface
/// @param x destination column
/// @param y destination row
/// @param tile `size` rows of `size` pixels
/// @param size the tile's side in pixels
template <typename Access>
void copy_tile(
    const Access& access,
    typename Access::Surface& dst,
    int32_t x,
    int32_t y,
    const typename Access::Pixel* tile,
    int32_t size
) noexcept {
    const int32_t pitch = access.pitch(dst);
    auto* out = pixel_at(access.pixels(dst), pitch, x, y);
    for (int32_t row = 0; row < size; ++row, out = step_bytes(out, pitch), tile += size) {
        for (int32_t i = 0; i < size; ++i) {
            out[i] = tile[i];
        }
    }
}

} // namespace oa::present::drawing
