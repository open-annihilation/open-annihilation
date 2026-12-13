// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms frame on its way to the window: a picture file's colours stored
// as the frame's 16-bit samples, a picture drawn into the frame, and the
// frame's samples turned into the pixels the window's textures and a
// snapshot take.
//
// The frame is 1-5-5-5: red in bits 10 to 14, green in bits 5 to 9, blue in
// bits 0 to 4. Bit 15 does not change the colour.
#pragma once

#include "oa/kingdoms/present/surface.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace oa::kingdoms::present::output {

/// One colour widened to eight bits a channel.
struct Channels {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
};

/// Widens one sample the way the game writes a picture file of its frame:
/// each channel's five bits in the top of the byte, the low three bits zero.
/// Bit 15 does not change the colour.
///
/// @param sample the frame's sample
/// @return red, green and blue
[[nodiscard]] Channels expand_sample(uint16_t sample) noexcept;

/// Packs one sample as the game copies it to a 5-6-5 display: red and green
/// move up one bit, the low green bit stays zero, blue stays, and bit 15 is
/// dropped.
///
/// @param sample the frame's sample
/// @return the display sample
[[nodiscard]] uint16_t sample_as_rgb565(uint16_t sample) noexcept;

/// Returns the colour a sample is shown in, as an opaque 32-bit window pixel
/// (0xffRRGGBB): each five-bit channel widened to eight bits by repeating
/// its top three bits below it, so that full intensity is 255. Bit 15 does
/// not change the colour.
///
/// @param sample the frame's sample
/// @return the window pixel
[[nodiscard]] uint32_t display_colour(uint16_t sample) noexcept;

/// Returns the sample a picture file's colour is stored as when the game
/// loads a JPEG picture: the top five bits of red, green and blue, with
/// bit 15 set.
///
/// @param red red, 0 to 255
/// @param green green, 0 to 255
/// @param blue blue, 0 to 255
/// @return the sample
[[nodiscard]] uint16_t picture_sample(uint8_t red, uint8_t green, uint8_t blue) noexcept;

/// Stores a decoded picture's rows of red, green and blue as samples
/// (picture_sample), row by row, into a frame of the picture's size. A
/// frame whose size is not the picture's ends the program, naming both
/// sizes.
///
/// @param rgb the first row: three bytes a pixel, red first
/// @param width pixels in a row
/// @param height rows
/// @param row_bytes bytes from one row to the next, at least `width` * 3
/// @param[out] picture the frame the samples go to
void store_picture(
    const uint8_t* rgb, int32_t width, int32_t height, int32_t row_bytes, surface::Frame& picture
) noexcept;

/// The access through which the shared drawing code (oa/present/drawing)
/// reads and writes a frame: its samples, its stride in bytes, its width and
/// its height.
struct FrameAccess {
    using Surface = surface::Frame;
    using Pixel = uint16_t;

    /// @return pixels in a row
    [[nodiscard]] static int32_t width(const Surface& frame) noexcept { return frame.width(); }

    /// @return rows
    [[nodiscard]] static int32_t height(const Surface& frame) noexcept { return frame.height(); }

    /// @return bytes from one row to the next
    [[nodiscard]] static int32_t pitch(const Surface& frame) noexcept {
        return frame.stride() * static_cast<int32_t>(sizeof(Pixel));
    }

    /// @return the first row. The drawing code writes only through a frame
    ///     it was given to change.
    [[nodiscard]] static Pixel* pixels(const Surface& frame) noexcept {
        return const_cast<Pixel*>(frame.pixels());
    }
};

/// Copies a whole picture into a frame with its first pixel at (x, y),
/// clipped to the frame (oa::present::drawing::copy_surface_clipped). Every
/// sample is copied as it is.
///
/// @param[in,out] frame the frame drawn into
/// @param picture the picture
/// @param x the frame's column of the picture's first pixel; may be negative
/// @param y the frame's row of the picture's first row; may be negative
void draw_picture(
    surface::Frame& frame, const surface::Frame& picture, int32_t x, int32_t y
) noexcept;

/// Converts a rectangle of a frame into opaque 32-bit window pixels
/// (display_colour), one row of `pixels` for each row of the rectangle. A
/// rectangle that leaves the frame converts nothing.
///
/// @param frame the frame
/// @param x the rectangle's first column
/// @param y the rectangle's first row
/// @param width columns
/// @param height rows
/// @param[out] pixels the first converted row, 4 bytes a pixel
/// @param pitch bytes from one row of `pixels` to the next
void convert_xrgb(
    const surface::Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    uint8_t* pixels,
    std::size_t pitch
) noexcept;

/// Converts a rectangle of a frame into 5-6-5 window pixels
/// (sample_as_rgb565), as convert_xrgb converts it into 32-bit pixels.
///
/// @param frame the frame
/// @param x the rectangle's first column
/// @param y the rectangle's first row
/// @param width columns
/// @param height rows
/// @param[out] pixels the first converted row, 2 bytes a pixel
/// @param pitch bytes from one row of `pixels` to the next
void convert_rgb565(
    const surface::Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    uint8_t* pixels,
    std::size_t pitch
) noexcept;

/// Writes 32-bit window pixels (0xXXRRGGBB words) as a binary PPM picture
/// (P6, 255 levels), replacing the file. The top byte is not written.
///
/// @param path the file
/// @param width pixels in a row, above 0
/// @param height rows, above 0
/// @param pixels the first row
/// @param pitch bytes from one row to the next, at least `width` * 4
/// @return false when the size is empty or the file cannot be written
[[nodiscard]] bool write_picture(
    const std::filesystem::path& path,
    int32_t width,
    int32_t height,
    const uint8_t* pixels,
    std::size_t pitch
);

/// Writes a frame as a binary PPM picture of its colours (display_colour),
/// replacing the file.
///
/// @param path the file
/// @param frame the frame
/// @return false when the frame is empty or the file cannot be written
[[nodiscard]] bool write_snapshot(const std::filesystem::path& path, const surface::Frame& frame);

} // namespace oa::kingdoms::present::output
