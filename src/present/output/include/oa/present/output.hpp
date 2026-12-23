// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A frame on its way to the window: where it is drawn, a letterbox or whole
// steps; the colours a 1-5-5-5 sample is shown in; and a snapshot of finished
// rows as a binary PPM picture.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace oa::present::output {

/// Where a frame sits in the window, in window pixels.
struct Place {
    float x{};      ///< left edge
    float y{};      ///< top edge
    float width{};  ///< width
    float height{}; ///< height
};

/// Places a frame in a window.
///
/// Whole steps use the greatest whole scale that fits, at least 1, and centre
/// the frame. Otherwise the frame fills the window's width or its height,
/// whichever keeps the frame's shape, and the other side is centred. A window
/// of the frame's own shape is filled. An empty size places nothing.
///
/// @param output_width the window's width, in pixels
/// @param output_height the window's height, in pixels
/// @param frame_width the frame's width, in its own pixels
/// @param frame_height the frame's height, in its own pixels
/// @param whole_steps true for whole steps
/// @return the frame's place; empty when a size is empty
[[nodiscard]] Place place(
    int output_width, int output_height, int frame_width, int frame_height, bool whole_steps
) noexcept;

/// One colour, eight bits a channel.
struct Channels {
    uint8_t red{};   ///< red
    uint8_t green{}; ///< green
    uint8_t blue{};  ///< blue
};

/// Widens a five-bit channel to eight bits by repeating its top three bits
/// below it, so that full intensity is 255.
///
/// @param five the channel, 0 to 31
/// @return the channel, 0 to 255
[[nodiscard]] constexpr uint32_t widen_five_bits(uint32_t five) noexcept {
    return (five << 3) | (five >> 2);
}

/// Widens a six-bit channel to eight bits by repeating its top two bits
/// below it, so that full intensity is 255.
///
/// @param six the channel, 0 to 63
/// @return the channel, 0 to 255
[[nodiscard]] constexpr uint32_t widen_six_bits(uint32_t six) noexcept {
    return (six << 2) | (six >> 4);
}

/// Splits a 1-5-5-5 sample (red in bits 10 to 14, green in bits 5 to 9, blue
/// in bits 0 to 4) into channels with each five bits at the top of its byte
/// and the low three bits zero. Bit 15 does not change the colour.
///
/// @param sample the sample
/// @return red, green and blue
[[nodiscard]] constexpr Channels rgb1555_top_bits(uint16_t sample) noexcept {
    return Channels{
        static_cast<uint8_t>((sample >> 7) & 0xf8u),
        static_cast<uint8_t>((sample >> 2) & 0xf8u),
        static_cast<uint8_t>(sample << 3),
    };
}

/// Packs a 1-5-5-5 sample as a 5-6-5 word: red and green move up one bit,
/// the low green bit stays zero, blue stays, and bit 15 is dropped.
///
/// @param sample the sample
/// @return the 5-6-5 word
[[nodiscard]] constexpr uint16_t rgb1555_as_rgb565(uint16_t sample) noexcept {
    return static_cast<uint16_t>(((sample & 0x7fffu) << 1) - (sample & 0x1fu));
}

/// Returns the colour of a 1-5-5-5 sample as an opaque 32-bit pixel
/// (0xffRRGGBB), each channel widened by widen_five_bits. Bit 15 does not
/// change the colour.
///
/// @param sample the sample
/// @return the pixel
[[nodiscard]] constexpr uint32_t rgb1555_display(uint16_t sample) noexcept {
    return 0xff000000u | (widen_five_bits((sample >> 10) & 0x1fu) << 16) |
           (widen_five_bits((sample >> 5) & 0x1fu) << 8) | widen_five_bits(sample & 0x1fu);
}

/// Returns the colour of a 5-6-5 word as an opaque 32-bit pixel
/// (0xffRRGGBB): red and blue widened by widen_five_bits, green by
/// widen_six_bits.
///
/// @param word the 5-6-5 word
/// @return the pixel
[[nodiscard]] constexpr uint32_t rgb565_display(uint16_t word) noexcept {
    return 0xff000000u | (widen_five_bits(word >> 11) << 16) |
           (widen_six_bits((word >> 5) & 0x3fu) << 8) | widen_five_bits(word & 0x1fu);
}

/// Returns the colour a 1-5-5-5 sample has on a 5-6-5 display, as an opaque
/// 32-bit pixel: the sample packed by rgb1555_as_rgb565, then widened by
/// rgb565_display. Green's low bit is clear before it is widened, so full
/// green is 251.
///
/// @param sample the sample
/// @return the pixel
[[nodiscard]] constexpr uint32_t rgb1555_rgb565_display(uint16_t sample) noexcept {
    return rgb565_display(rgb1555_as_rgb565(sample));
}

/// The pixels a snapshot's rows hold.
enum class SnapshotFormat : uint8_t {
    rgb24,    ///< red, green and blue bytes, 3 bytes a pixel
    xrgb8888, ///< 0xXXRRGGBB words, 4 bytes a pixel; the top byte is not written
};

/// Writes finished rows as a binary PPM picture (P6, 255 levels), replacing
/// the file. Nothing is converted but the order of a word's bytes. A picture
/// with no rows or no columns is written as its header alone.
///
/// @param path the file
/// @param rows the first row
/// @param pitch bytes from one row to the next, at least `width` pixels
/// @param width pixels in a row
/// @param height rows
/// @param format the pixels `rows` holds
/// @return false when a size is negative, `rows` is null with pixels to
///     write, `pitch` is less than a row, or the file cannot be written
[[nodiscard]] bool write_ppm_snapshot(
    const std::filesystem::path& path,
    const uint8_t* rows,
    std::size_t pitch,
    int32_t width,
    int32_t height,
    SnapshotFormat format
);

} // namespace oa::present::output
