// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sprite draws onto a surface, over the caller's records (access.hpp). The
// tables a draw reads are the caller's arguments; nothing here reads a
// display. Each draw places the sprite rectangle at (x, y) less its hotspot
// and trims it to the target's clip and band.
#pragma once

#include "oa/present/drawing/access.hpp"
#include "oa/present/drawing/copy.hpp"
#include "oa/present/drawing/rle.hpp"
#include "oa/present/drawing/surface.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::present::drawing {

/// Restores transparency at or below an inclusive depth threshold.
/// Both planes have one byte per pixel and no row padding.
inline void clear_below_depth(
    uint8_t* pixel, const uint8_t* depth, uint32_t total, uint8_t key, uint8_t threshold
) noexcept {
    for (uint32_t i = 0; i < total; ++i)
        if (depth[i] <= threshold)
            pixel[i] = key;
}

/// Places a sprite: its rectangle at (x, y) less its hotspot, trimmed to the target's clip and band.
///
/// @param access the caller's record access
/// @param target surface drawn on
/// @param sprite sprite placed
/// @param x target column of the hotspot
/// @param y target row of the hotspot
/// @param[out] src the sprite rectangle left to draw
/// @param[out] dst where it lands
/// @return false when nothing shows: either rectangle is empty after the trim
template <typename Access>
bool place_sprite(
    const Access& access,
    const typename Access::Surface& target,
    const typename Access::Sprite& sprite,
    int32_t x,
    int32_t y,
    typename Access::Rect& src,
    typename Access::Rect& dst
) noexcept {
    const int32_t width = access.width(sprite);
    const int32_t height = access.height(sprite);
    src = typename Access::Rect{0, 0, width - 1, height - 1};
    dst.x1 = x - access.origin_x(sprite);
    dst.y1 = y - access.origin_y(sprite);
    dst.x2 = width - 1 + dst.x1;
    dst.y2 = height - 1 + dst.y1;
    trim_to_surface(access, src, dst, target);
    return dst.x1 <= dst.x2 && dst.y1 <= dst.y2 && src.x1 <= src.x2 && src.y1 <= src.y2;
}

/// Returns a row sprite's stream through one of its rows.
///
/// The sprite record holds no stream size, so the rows are found through
/// their length words as the sprite's producer laid them out. The decoders
/// then read each row's commands only inside that row.
///
/// @param access the caller's record access
/// @param sprite row sprite
/// @param last_row index of the last row a draw decodes
/// @return the stream from its first row to the end of `last_row`
template <typename Access>
[[nodiscard]] std::span<const uint8_t> sprite_rows(
    const Access& access, const typename Access::Sprite& sprite, int32_t last_row
) noexcept {
    const uint8_t* stream = access.row_commands(sprite);
    size_t size = 0;
    for (int32_t row = 0; row <= last_row; ++row) {
        const size_t length =
            static_cast<size_t>(stream[size]) | (static_cast<size_t>(stream[size + 1]) << 8);
        size += rle_row_length_bytes + length;
    }
    return {stream, size};
}

/// The other-form draw of a caller whose sprites have no form but raw and row commands.
struct NoOtherForm {
    /// Draws nothing.
    ///
    /// @return false: the sprite is drawn as row commands
    template <typename Surface, typename Sprite, typename Rect>
    bool operator()(Surface&, const Sprite&, const Rect&, const Rect&) const noexcept {
        return false;
    }
};

/// Draws a sprite blended through a table (defined below; draw_sprite draws
/// a blended child through it).
template <typename Access>
void draw_sprite_blended(
    const Access& access,
    typename Access::Surface& target,
    const typename Access::Sprite* sprite,
    int32_t x,
    int32_t y,
    const uint8_t* table
) noexcept;

/// Draws a sprite with its key transparent, clipped to the target's clip rectangle.
///
/// Raw sprites are copied keyed. A sprite the other-form draw takes is drawn
/// by it; any other is decoded as row commands. A composite sprite draws each
/// child the same way, or blended through `alpha_table` when the child is
/// drawn blended, unless `as_leaf` asks for the composite itself.
///
/// @param access the caller's record access
/// @param[in,out] target target surface
/// @param sprite sprite to draw; null draws nothing
/// @param x target column of the sprite hotspot
/// @param y target row of the sprite hotspot
/// @param alpha_table 256x256 table a blended child is drawn through; null
///     leaves blended children undrawn
/// @param as_leaf draws a composite from its own data as if it had no children
/// @param other draws a placed sprite of a form that is neither raw nor row
///     commands and returns true, or returns false; called as
///     other(target, sprite, dst, src)
template <typename Access, typename Other = NoOtherForm>
void draw_sprite(
    const Access& access,
    typename Access::Surface& target,
    const typename Access::Sprite* sprite,
    int32_t x,
    int32_t y,
    const uint8_t* alpha_table,
    bool as_leaf = false,
    Other other = {}
) noexcept {
    if (sprite == nullptr) {
        return;
    }
    const int32_t children = access.child_count(*sprite);
    if (!as_leaf && children != 0) {
        for (int32_t i = 0; i < children; ++i) {
            const auto* child = access.child(*sprite, i);
            if (!access.child_blended(*child)) {
                draw_sprite(access, target, child, x, y, alpha_table, false, other);
            } else {
                draw_sprite_blended(access, target, child, x, y, alpha_table);
            }
        }
        return;
    }
    typename Access::Rect src{};
    typename Access::Rect dst{};
    if (!place_sprite(access, target, *sprite, x, y, src, dst)) {
        return;
    }
    if (access.raw(*sprite)) {
        copy_plane_rect(
            plane_of(access, target),
            sprite_plane(access, *sprite),
            src,
            dst,
            [key = access.key(*sprite)](auto* out, auto value) {
                if (value != key) {
                    *out = value;
                }
            }
        );
    } else if (!other(target, *sprite, dst, src)) {
        decode_rle_rows(
            access.pixels(target),
            access.pitch(target),
            dst,
            sprite_rows(access, *sprite, src.y2),
            src
        );
    }
}

/// Draws a sprite blended through a table: each pixel takes
/// table[sprite pixel * 256 + target pixel].
///
/// Composite sprites draw each child blended through the same table.
///
/// @param access the caller's record access; its pixel is 8 bits
/// @param[in,out] target target surface
/// @param sprite sprite to draw; null draws nothing
/// @param x target column of the sprite hotspot
/// @param y target row of the sprite hotspot
/// @param table 256 rows of 256 pixels; null draws nothing
template <typename Access>
void draw_sprite_blended(
    const Access& access,
    typename Access::Surface& target,
    const typename Access::Sprite* sprite,
    int32_t x,
    int32_t y,
    const uint8_t* table
) noexcept {
    if (table == nullptr || sprite == nullptr) {
        return;
    }
    const int32_t children = access.child_count(*sprite);
    if (children != 0) {
        for (int32_t i = 0; i < children; ++i) {
            draw_sprite_blended(access, target, access.child(*sprite, i), x, y, table);
        }
        return;
    }
    typename Access::Rect src{};
    typename Access::Rect dst{};
    if (!place_sprite(access, target, *sprite, x, y, src, dst)) {
        return;
    }
    if (access.raw(*sprite)) {
        copy_plane_blended(
            plane_of(access, target),
            sprite_plane(access, *sprite),
            src,
            dst,
            access.key(*sprite),
            table
        );
    } else {
        decode_rle_rows_blended(
            access.pixels(target),
            access.pitch(target),
            dst,
            sprite_rows(access, *sprite, src.y2),
            src,
            table
        );
    }
}

/// Draws a sprite through one row of a light table.
///
/// Row sprites are remapped through row `level` of `light_table`.
///
/// @param access the caller's record access; its pixel is 8 bits
/// @param[in,out] target target surface
/// @param sprite sprite to draw; null draws nothing
/// @param x target column of the sprite hotspot
/// @param y target row of the sprite hotspot
/// @param level light table row (256 bytes each)
/// @param light_table the light table
/// @param alpha_table the table composite children are drawn blended through
/// @quirk Raw sprites pass `level` as the transparent key and blend through
///     the light table's first rows instead, and composite sprites draw their
///     children blended through `alpha_table`.
template <typename Access>
void draw_sprite_lit(
    const Access& access,
    typename Access::Surface& target,
    const typename Access::Sprite* sprite,
    int32_t x,
    int32_t y,
    int32_t level,
    const uint8_t* light_table,
    const uint8_t* alpha_table
) noexcept {
    if (sprite == nullptr) {
        return;
    }
    const int32_t children = access.child_count(*sprite);
    if (children != 0) {
        for (int32_t i = 0; i < children; ++i) {
            draw_sprite_blended(access, target, access.child(*sprite, i), x, y, alpha_table);
        }
        return;
    }
    typename Access::Rect src{};
    typename Access::Rect dst{};
    if (!place_sprite(access, target, *sprite, x, y, src, dst)) {
        return;
    }
    if (access.raw(*sprite)) {
        copy_plane_blended(
            plane_of(access, target),
            sprite_plane(access, *sprite),
            src,
            dst,
            static_cast<uint8_t>(level),
            light_table
        );
    } else {
        decode_rle_rows_remapped(
            access.pixels(target),
            access.pitch(target),
            dst,
            sprite_rows(access, *sprite, src.y2),
            src,
            light_table + static_cast<std::ptrdiff_t>(level) * table_row_bytes
        );
    }
}

/// Lights the pixels under a sprite through a light table: each of the
/// sprite's ramp pixels selects the table row (pixel - ramp_base) that
/// relights the pixel under it.
///
/// Composite sprites light through each child.
///
/// @param access the caller's record access; its pixel is 8 bits
/// @param[in,out] target target surface
/// @param sprite sprite whose pixels select the rows; null, or null data, draws nothing
/// @param x target column of the sprite hotspot
/// @param y target row of the sprite hotspot
/// @param light_table the light table
/// @param ramp_base the caller's first palette index of its light ramp
template <typename Access>
void draw_sprite_shadow(
    const Access& access,
    typename Access::Surface& target,
    const typename Access::Sprite* sprite,
    int32_t x,
    int32_t y,
    const uint8_t* light_table,
    int32_t ramp_base
) noexcept {
    if (sprite == nullptr) {
        return;
    }
    const int32_t children = access.child_count(*sprite);
    if (children != 0) {
        for (int32_t i = 0; i < children; ++i) {
            draw_sprite_shadow(
                access, target, access.child(*sprite, i), x, y, light_table, ramp_base
            );
        }
        return;
    }
    typename Access::Rect src{};
    typename Access::Rect dst{};
    if (!access.has_data(*sprite) || !place_sprite(access, target, *sprite, x, y, src, dst)) {
        return;
    }
    if (access.raw(*sprite)) {
        copy_plane_shaded(
            plane_of(access, target),
            sprite_plane(access, *sprite),
            src,
            dst,
            access.key(*sprite),
            light_table,
            ramp_base
        );
    } else {
        decode_rle_rows_shaded(
            access.pixels(target),
            access.pitch(target),
            dst,
            sprite_rows(access, *sprite, src.y2),
            src,
            light_table,
            ramp_base
        );
    }
}

/// Draws a sprite opaquely: raw sprites ignore the key.
///
/// Row sprites decode as draw_sprite does, and composite sprites draw their
/// children as draw_sprite does.
///
/// @param access the caller's record access
/// @param[in,out] target target surface
/// @param sprite sprite to draw; null draws nothing
/// @param x target column of the sprite hotspot
/// @param y target row of the sprite hotspot
/// @param alpha_table the table a blended child is drawn through
template <typename Access>
void draw_sprite_opaque(
    const Access& access,
    typename Access::Surface& target,
    const typename Access::Sprite* sprite,
    int32_t x,
    int32_t y,
    const uint8_t* alpha_table
) noexcept {
    if (sprite == nullptr) {
        return;
    }
    const int32_t children = access.child_count(*sprite);
    if (children != 0) {
        for (int32_t i = 0; i < children; ++i) {
            const auto* child = access.child(*sprite, i);
            if (!access.child_blended(*child)) {
                draw_sprite(access, target, child, x, y, alpha_table);
            } else {
                draw_sprite_blended(access, target, child, x, y, alpha_table);
            }
        }
        return;
    }
    typename Access::Rect src{};
    typename Access::Rect dst{};
    if (!place_sprite(access, target, *sprite, x, y, src, dst)) {
        return;
    }
    if (access.raw(*sprite)) {
        copy_plane_rect(
            plane_of(access, target),
            sprite_plane(access, *sprite),
            src,
            dst,
            [](auto* out, auto value) { *out = value; }
        );
    } else {
        decode_rle_rows(
            access.pixels(target),
            access.pitch(target),
            dst,
            sprite_rows(access, *sprite, src.y2),
            src
        );
    }
}

/// Grays the target pixels under a raw sprite's non-key pixels through a 256-byte table.
///
/// Only raw sprites draw; a composite sprite grays each raw child.
///
/// @param access the caller's record access; its pixel is 8 bits
/// @param[in,out] target target surface
/// @param sprite mask sprite; null, or not raw, draws nothing
/// @param x target column of the sprite hotspot
/// @param y target row of the sprite hotspot
/// @param gray_table 256-byte remap table
template <typename Access>
void draw_sprite_gray(
    const Access& access,
    typename Access::Surface& target,
    const typename Access::Sprite* sprite,
    int32_t x,
    int32_t y,
    const uint8_t* gray_table
) noexcept {
    if (sprite == nullptr || !access.raw(*sprite)) {
        return;
    }
    const int32_t children = access.child_count(*sprite);
    if (children != 0) {
        for (int32_t i = 0; i < children; ++i) {
            draw_sprite_gray(access, target, access.child(*sprite, i), x, y, gray_table);
        }
        return;
    }
    typename Access::Rect src{};
    typename Access::Rect dst{};
    if (!place_sprite(access, target, *sprite, x, y, src, dst)) {
        return;
    }
    remap_plane_under_mask(
        plane_of(access, target),
        sprite_plane(access, *sprite),
        src,
        dst,
        access.key(*sprite),
        gray_table
    );
}

/// Clears to 0 every other target pixel under a raw sprite's non-key pixels, in a checkerboard.
///
/// A pixel is cleared when its row + column + `phase` is even. Composite
/// sprites erase each child.
///
/// @param access the caller's record access
/// @param[in,out] target target surface
/// @param sprite mask sprite; null, or not raw, draws nothing
/// @param x target column of the sprite hotspot
/// @param y target row of the sprite hotspot
/// @param phase checkerboard shift; its low bit selects the half
template <typename Access>
void erase_sprite_dithered(
    const Access& access,
    typename Access::Surface& target,
    const typename Access::Sprite* sprite,
    int32_t x,
    int32_t y,
    int32_t phase
) noexcept {
    using Pixel = typename Access::Pixel;
    if (sprite == nullptr || !access.raw(*sprite)) {
        return;
    }
    const int32_t children = access.child_count(*sprite);
    if (children != 0) {
        for (int32_t i = 0; i < children; ++i) {
            erase_sprite_dithered(access, target, access.child(*sprite, i), x, y, phase);
        }
        return;
    }
    typename Access::Rect src{};
    typename Access::Rect dst{};
    if (!place_sprite(access, target, *sprite, x, y, src, dst)) {
        return;
    }
    const Plane<Pixel> out_plane = plane_of(access, target);
    const Plane<Pixel> in_plane = sprite_plane(access, *sprite);
    const Pixel key = access.key(*sprite);
    int32_t src_row = src.y1;
    for (int32_t row = dst.y1; row <= dst.y2; ++row, ++src_row) {
        Pixel* out = pixel_at(out_plane.pixels, out_plane.pitch, dst.x1, row);
        const Pixel* in = pixel_at<const Pixel>(in_plane.pixels, in_plane.pitch, src.x1, src_row);
        const Pixel* last = out + (dst.x2 - dst.x1);
        if (((row + dst.x1 + phase) & 1) != 0) {
            ++out;
            ++in;
        }
        for (; out <= last; out += 2, in += 2) {
            if (*in != key) {
                *out = 0;
            }
        }
    }
}

} // namespace oa::present::drawing
