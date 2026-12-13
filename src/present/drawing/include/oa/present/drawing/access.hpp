// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a caller gives the drawing code: an access object that reads and
// writes its own surface and sprite records. Nothing here names one game's
// layout, pixel size or table.
//
// A surface access `A` has these members, for its surface record
// `A::Surface`:
//
//   using Surface;           the surface record
//   using Pixel;             one pixel: uint8_t for palette pixels, or a
//                            wider unsigned type
//   using Rect;              an aggregate of four int32_t, x1, y1, x2, y2,
//                            in that order; edges are inclusive
//   int32_t width(const Surface&);
//   int32_t height(const Surface&);
//   int32_t pitch(const Surface&);      bytes from one row to the next
//   Pixel* pixels(const Surface&);      the first row
//   Rect clip(const Surface&);          the inclusive clip
//   void set_clip(Surface&, const Rect&);
//   int16_t origin_x(const Surface&);   the hotspot
//   int16_t origin_y(const Surface&);
//   Rows band(const Surface&);          the rows draws may change; a record
//                                       with no band returns every_row()
//   void describe(Surface&, int32_t width, int32_t height, int32_t pitch,
//                 Pixel* pixels, int16_t origin_x, int16_t origin_y);
//                                       stores those fields and whatever
//                                       else the record keeps for a memory
//                                       surface; the clip is not set
//   bool clear_allowed(const Surface&); whether clear_surface fills it
//
// A sprite access adds, for its sprite record `A::Sprite`:
//
//   using Sprite;
//   int32_t width(const Sprite&);
//   int32_t height(const Sprite&);
//   int16_t origin_x(const Sprite&);
//   int16_t origin_y(const Sprite&);
//   Pixel key(const Sprite&);           the transparent pixel
//   bool raw(const Sprite&);            pixels, not row commands
//   int32_t child_count(const Sprite&); 0 for a sprite that is not a
//                                       composite
//   bool child_blended(const Sprite&);  a child that its composite draws
//                                       blended
//   const Sprite* child(const Sprite&, int32_t index);
//   bool has_data(const Sprite&);       whether the pixel or row-command
//                                       pointer is set
//   Pixel* pixels(const Sprite&);       a raw sprite's pixels, width per row
//   const uint8_t* row_commands(const Sprite&); a row sprite's stream
//
// A display access has, for its display record `A::Display`:
//
//   using Display;
//   int32_t use_active_surface(const Display&);
//   void set_use_active_surface(Display&, int32_t);
//   Surface* active_surface(const Display&);
//   void set_active_surface(Display&, Surface*);
//   const Surface* idle_surface(const Display&);
//                                       what a lock copies when the display
//                                       does not draw on its active surface;
//                                       null copies nothing
//
// Every member may be static. An access that resolves its record's 32-bit
// references keeps what it needs to do so.
#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace oa::present::drawing {

/// The rows of a surface its draws may change: from `first` up to but not
/// including `end`.
struct Rows {
    int32_t first{}; ///< the first row
    int32_t end{};   ///< the row after the last
};

/// Returns every row a 32-bit row number names, for a record with no band.
///
/// @return the rows from the lowest row number to the highest
[[nodiscard]] constexpr Rows every_row() noexcept {
    return {std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max()};
}

/// Bytes in one row of a blend, shade or light table: one for each palette
/// index. A table draw selects a row with an 8-bit pixel.
inline constexpr int32_t table_row_bytes = 0x100;

/// Returns the pixel at a column and row of a plane.
///
/// @param pixels the plane's first row
/// @param pitch bytes from one row to the next
/// @param x column
/// @param y row
/// @return the pixel's address
template <typename Pixel>
[[nodiscard]] Pixel* pixel_at(Pixel* pixels, int32_t pitch, int32_t x, int32_t y) noexcept {
    if constexpr (sizeof(Pixel) == 1) {
        return pixels + static_cast<std::ptrdiff_t>(y) * pitch + x;
    } else {
        using Byte = std::conditional_t<std::is_const_v<Pixel>, const uint8_t, uint8_t>;
        auto* row = reinterpret_cast<Byte*>(pixels) + static_cast<std::ptrdiff_t>(y) * pitch;
        return reinterpret_cast<Pixel*>(row) + x;
    }
}

/// Steps a pixel pointer by a number of bytes.
///
/// @param pixel the pixel
/// @param bytes bytes to step; a pitch, or a pitch less a run of pixels
/// @return the pixel that many bytes on
template <typename Pixel>
[[nodiscard]] Pixel* step_bytes(Pixel* pixel, std::ptrdiff_t bytes) noexcept {
    if constexpr (sizeof(Pixel) == 1) {
        return pixel + bytes;
    } else {
        using Byte = std::conditional_t<std::is_const_v<Pixel>, const uint8_t, uint8_t>;
        return reinterpret_cast<Pixel*>(reinterpret_cast<Byte*>(pixel) + bytes);
    }
}

} // namespace oa::present::drawing
