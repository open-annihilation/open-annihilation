// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The software cursor both games draw: a game's cursor frames and hot spots
// (CursorSet), the stamp of one frame onto a picture of any pixel type
// (paint_cursor), and the pixels kept under a cursor that is drawn over a
// frame which is not drawn again (save_under, restore_under, move_cursor,
// CursorOverlay). The planes are copy.hpp's; choosing the cursor and stepping
// its animation stay the game's.
#pragma once

#include "oa/present/drawing/copy.hpp"

#include <cstdint>
#include <span>

namespace oa::present {

/// One frame of a cursor as a game's CursorSet gives it. A game's picture is
/// either palette indices or 1-5-5-5 samples; the other span is empty.
struct CursorPicture {
    int32_t width{};  ///< pixels in a row; 0 when the game has no such frame
    int32_t height{}; ///< rows
    int32_t hot_x{};  ///< column of the picture that lies on the pointer's point
    int32_t hot_y{};  ///< row of the picture that lies on the pointer's point
    /// Palette indices, `width` to a row.
    std::span<const uint8_t> indices{};
    /// One byte beside each index: 0 for a clear pixel. Empty where `key`
    /// says which pixels are clear.
    std::span<const uint8_t> coverage{};
    /// 1-5-5-5 samples, `width` to a row.
    std::span<const uint16_t> samples{};
    /// The index or sample of a clear pixel, where no coverage says so.
    uint32_t key{};
};

/// Names, for CursorSet::frame, the cursor the game shows now, at the frame
/// its own animation has reached. A game whose GUI holds the shown picture
/// answers it; `tick` is then not read.
inline constexpr int32_t shown_cursor = -1;

/// A game's cursor frames and hot spots. The game fills one and keeps
/// choosing the cursor; the set keeps no clock.
struct CursorSet {
    void* context{}; ///< handed to `frame`
    int32_t count{}; ///< the cursors the game has, numbered from 0

    /// Gives one frame of one cursor.
    ///
    /// @param context CursorSet::context
    /// @param cursor the cursor's number, or shown_cursor
    /// @param tick the frame of that cursor, counted by the game's own
    ///     animation from 0
    /// @return the picture, its size, hot spot and key; its spans stay valid
    ///     until the next call. A width of 0: the game has no such frame
    CursorPicture (*frame)(void* context, int32_t cursor, int32_t tick){};
};

} // namespace oa::present

namespace oa::present::drawing {

/// A software cursor drawn over each presented frame, with the pixels under
/// it kept so the frame can be put back.
template <typename Pixel>
struct CursorOverlay {
    int32_t x{}; ///< the pointer's column on the frame
    int32_t y{}; ///< the pointer's row on the frame
    /// The game's cursor picture, which the game's own sprite draw reads;
    /// null draws nothing.
    const void* picture{};
    int32_t save_x{};       ///< the frame column the first kept pixel came from
    int32_t save_y{};       ///< the frame row the first kept pixel came from
    Plane<Pixel> backing{}; ///< the pixels under the cursor; the draw sets its size
    int32_t enabled{};      ///< non-zero once the game has a cursor to draw
    int32_t visible{};      ///< non-zero while presented frames show it
};

/// Stamps a cursor picture onto a picture of another pixel type, clipped to
/// the destination.
///
/// @param[in,out] dst the picture drawn on
/// @param src the cursor's pixels; a source wider than what is drawn has the
///     drawn part as its width and height and its own row as its pitch
/// @param x destination column of the source's first pixel; may be negative
/// @param y destination row of the source's first row; may be negative
/// @param put writes one destination pixel from a source pixel, or leaves
///     it where the source pixel is clear
template <typename Dst, typename Src, typename Put>
void paint_cursor(Plane<Dst>& dst, const Plane<Src>& src, int32_t x, int32_t y, Put put) noexcept {
    copy_plane_clipped(dst, src, x, y, put);
}

/// Keeps the part of a frame a cursor is about to cover, a row at a time.
///
/// The part of `backing` that lies outside the frame is left as it was.
///
/// @param[in,out] backing receives the pixels; its width and height are the
///     cursor's
/// @param target the frame
/// @param x frame column of the backing's first pixel; may be negative
/// @param y frame row of the backing's first row; may be negative
/// @param row copies one row, called as `row(out, in, width)`; a game
///     whose copy has an order of its own within a row passes it here
template <typename Pixel, typename Row>
void save_under(
    Plane<Pixel>& backing, const Plane<Pixel>& target, int32_t x, int32_t y, Row row
) noexcept {
    const auto reversed = [](int32_t value) {
        return static_cast<int32_t>(0U - static_cast<uint32_t>(value));
    };
    copy_plane_rows(backing, target, reversed(x), reversed(y), row);
}

/// Keeps the part of a frame a cursor is about to cover.
///
/// The part of `backing` that lies outside the frame is left as it was.
///
/// @param[in,out] backing receives the pixels; its width and height are the
///     cursor's
/// @param target the frame
/// @param x frame column of the backing's first pixel; may be negative
/// @param y frame row of the backing's first row; may be negative
template <typename Pixel>
void save_under(Plane<Pixel>& backing, const Plane<Pixel>& target, int32_t x, int32_t y) noexcept {
    save_under(backing, target, x, y, [](Pixel* out, const Pixel* in, int32_t width) {
        for (int32_t i = 0; i < width; ++i) {
            out[i] = in[i];
        }
    });
}

/// Puts kept pixels back on a frame, a row at a time.
///
/// @param[in,out] target the frame
/// @param backing the kept pixels
/// @param x frame column of the backing's first pixel; may be negative
/// @param y frame row of the backing's first row; may be negative
/// @param row copies one row, called as `row(out, in, width)`
template <typename Pixel, typename Row>
void restore_under(
    Plane<Pixel>& target, const Plane<Pixel>& backing, int32_t x, int32_t y, Row row
) noexcept {
    copy_plane_rows(target, backing, x, y, row);
}

/// Puts kept pixels back on a frame.
///
/// @param[in,out] target the frame
/// @param backing the kept pixels
/// @param x frame column of the backing's first pixel; may be negative
/// @param y frame row of the backing's first row; may be negative
template <typename Pixel>
void restore_under(
    Plane<Pixel>& target, const Plane<Pixel>& backing, int32_t x, int32_t y
) noexcept {
    restore_under(target, backing, x, y, [](Pixel* out, const Pixel* in, int32_t width) {
        for (int32_t i = 0; i < width; ++i) {
            out[i] = in[i];
        }
    });
}

/// Moves a drawn cursor to a new place on a frame that is not drawn again,
/// without the frame ever showing neither cursor.
///
/// The frame under the new place is captured and, where the old place
/// overlaps it, corrected from the kept pixels. The cursor is painted on a
/// copy of that, and only then do the old place's pixels and the painted
/// copy reach the frame. The capture becomes the kept pixels.
///
/// @param[in,out] target the frame, with the cursor drawn at the kept place
/// @param[in,out] saved the pixels kept under the drawn cursor; takes the
///     capture's size and pixels
/// @param[in,out] capture scratch of the new cursor's size
/// @param[in,out] composed scratch of the new cursor's size
/// @param[in,out] saved_x frame column the kept pixels came from; becomes `x`
/// @param[in,out] saved_y frame row the kept pixels came from; becomes `y`
/// @param x frame column of the new cursor's first pixel
/// @param y frame row of the new cursor's first row
/// @param paint draws the cursor on `composed`, which it is handed, with
///     the cursor's first pixel at the plane's first
template <typename Pixel, typename Paint>
void move_cursor(
    Plane<Pixel>& target,
    Plane<Pixel>& saved,
    Plane<Pixel>& capture,
    Plane<Pixel>& composed,
    int32_t& saved_x,
    int32_t& saved_y,
    int32_t x,
    int32_t y,
    Paint paint
) noexcept {
    const auto apart = [](int32_t a, int32_t b) {
        return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
    };
    save_under(capture, target, x, y);
    restore_under(capture, saved, apart(saved_x, x), apart(saved_y, y));
    restore_under(composed, capture, 0, 0);
    paint(composed);
    restore_under(saved, composed, apart(x, saved_x), apart(y, saved_y));
    restore_under(target, saved, saved_x, saved_y);
    restore_under(target, composed, x, y);
    saved.width = capture.width;
    saved.height = capture.height;
    saved.pitch = capture.pitch;
    restore_under(saved, capture, 0, 0);
    saved_x = x;
    saved_y = y;
}

} // namespace oa::present::drawing
