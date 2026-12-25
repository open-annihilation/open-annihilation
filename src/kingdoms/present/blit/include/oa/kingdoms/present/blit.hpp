// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Copying Kingdoms pictures onto a 16-bit frame.
#pragma once

#include "oa/kingdoms/present/surface.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::present::blit {

/// How a source sample meets the sample already in the frame.
enum class Blend : int32_t {
    copy = 0,     ///< the source replaces the frame
    average = 1,  ///< the source and the frame are averaged
    weighted = 2, ///< the source and the frame are weighted by the corner coverage
};

/// Coverage at the four corners of the destination rectangle, each 0 to 255.
struct Shade {
    uint8_t top_left{};
    uint8_t top_right{};
    uint8_t bottom_right{};
    uint8_t bottom_left{};
};

/// A picture that can be drawn. A ramp selects indexed samples; without one, colours are used.
///
/// `packed` is the row stream read by the packed-row and index-run drawers.
struct Picture {
    int32_t width{};
    int32_t height{};
    const uint16_t* colours{}; ///< truecolour samples, `width` of them per row
    const uint8_t* indices{};  ///< palette indices, `width` of them per row
    const uint16_t* ramp{};    ///< 256 colours; non-null selects `indices`
    const uint8_t* packed{};   ///< packed row bytes
};

/// One draw onto a frame.
///
/// The destination edges are exclusive. For an unscaled draw the source right
/// edge is the exclusive end of each copied row, and the source bottom is the
/// exclusive end of a packed stream's rows. `x_step` and `y_step` are 16.16
/// fixed-point source steps for a scaled draw.
struct Draw {
    int32_t dest_x{};
    int32_t dest_y{};
    int32_t dest_right{};
    int32_t dest_bottom{};
    int32_t source_x{};
    int32_t source_y{};
    int32_t source_right{};
    int32_t source_bottom{};
    int32_t x_step{};
    int32_t y_step{};
    bool keyed{};
    uint16_t key{};
    Blend blend{};
    Shade shade{};
};

/// The parts a weighted blend divides a pixel into.
inline constexpr int32_t weight_shares = 32;

/// Finds how much of the source a weighted blend puts into each pixel of a
/// row. The coverage falls from corner to corner of the destination as it is
/// given, so one that was cut off has its corners where it was cut.
///
/// @param draw destination and coverage of its corners
/// @param row a row of the destination, frame pixels
/// @param[out] shares a share out of weight_shares for each column of the
///     destination; one for all of them at least
void weigh_row(const Draw& draw, int32_t row, std::span<uint8_t> shares);

/// Copies a picture one source sample per destination pixel.
///
/// Indexed samples expand through the ramp. A keyed index, or a keyed
/// truecolour sample, leaves the destination as it was. An empty row copies
/// nothing.
///
/// @param[in,out] frame frame that receives the picture
/// @param picture picture to copy
/// @param draw destination, source window, key and blend
void copy_picture(surface::Frame& frame, const Picture& picture, const Draw& draw);

/// Scales a picture into the destination rectangle.
///
/// The source position starts at the source origin in 16.16 and advances by
/// the steps. A one-pixel-wide truecolour picture with the key off repeats
/// its column and ignores the horizontal step. When that column is the
/// sample with only the high bit set, an average darkens the destination in
/// pairs, and a weighted blend darkens it from the destination alone.
///
/// @param[in,out] frame frame that receives the picture
/// @param picture picture to scale
/// @param draw destination, source origin, steps, key and blend
void scale_picture(surface::Frame& frame, const Picture& picture, const Draw& draw);

/// Copies index runs. Each row is a length, then alternating skip and literal counts.
///
/// A length byte with the high bit set takes the next byte as its low eight
/// bits. Counts start with a skip. The source top is how many rows to pass
/// over, and the source bottom is the first row that is not drawn.
///
/// @param[in,out] frame frame that receives the picture
/// @param picture picture whose packed bytes and ramp are read
/// @param draw destination, source window and blend
void copy_index_runs(surface::Frame& frame, const Picture& picture, const Draw& draw);

/// Copies packed rows. Each row is a byte count, then skip, literal and solid commands.
///
/// A command with the low bit set skips half of the rest of the byte. A
/// command with that bit clear and the next bit set repeats one index. Any
/// other command copies the following indices. The run length is one more
/// than the byte shifted down by two.
///
/// @param[in,out] frame frame that receives the picture
/// @param picture picture whose packed bytes and ramp are read
/// @param draw destination, source window and blend
void copy_packed_rows(surface::Frame& frame, const Picture& picture, const Draw& draw);

/// Leaves the frame unchanged. A packed picture is not drawn when it is scaled.
///
/// @param frame frame that is left as it was
/// @param picture unused picture
/// @param draw unused draw
void scale_packed_rows(surface::Frame& frame, const Picture& picture, const Draw& draw);

} // namespace oa::kingdoms::present::blit
