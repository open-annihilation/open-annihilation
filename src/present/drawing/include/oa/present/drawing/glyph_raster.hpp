// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// 1-bit character drawing both games share. The frame and the font are the
// caller's: field tables name where the pixels, the row stride and the font's
// height, baseline, first code and glyph offsets sit. No record from one
// game is built in.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::present::drawing::glyph_raster {

/// Where the pixels and the row stride sit in the caller's frame record.
struct FrameFields {
    /// Offset of the pointer to the first pixel. The pointer is native.
    uint16_t pixels{};
    /// Offset of the signed row stride, in bytes. The stride is 32 bits.
    uint16_t pitch{};
};

/// Where the font's fixed fields sit, and how far apart the glyph offsets are.
struct FontFields {
    /// Offset of the height byte.
    uint16_t height{};
    /// Offset of the signed baseline byte.
    uint16_t baseline{};
    /// Offset of the first character code.
    uint16_t first_code{};
    /// Offset of the first glyph offset. Each entry is a little-endian
    /// 16-bit index into the font, and zero means the character has no glyph.
    uint16_t offsets{};
    /// Bytes from one glyph offset to the next.
    uint16_t offset_stride{};
};

/// Draws one line of a 1-bit font into the caller's frame, with no clipping.
///
/// The frame record holds a pointer to the first pixel and a signed row
/// stride. The font holds a height byte, a signed baseline byte, the first
/// character code and a table of glyph offsets. A glyph is a width byte,
/// then row-major bits, most significant bit first, packed continuously
/// across rows. Drawing stops at a NUL or a newline. A code below the first,
/// a glyph offset of zero, or a stride too small to hold an offset is
/// skipped and the pen does not move. A set bit takes `fg`, a clear bit
/// takes `bg`, and either colour equal to `transparent` is left as it was.
/// The pen starts at column `x` of the row `y` minus the signed baseline.
///
/// @param[in,out] frame the caller's frame record, or null to draw nothing
/// @param frame_size size of `frame` in bytes
/// @param frame_fields where the pixel pointer and the row stride sit
/// @param font the font bytes, or null to draw nothing
/// @param font_fields where the font's height, baseline, first code and
///        glyph offsets sit, and the stride of that offset table
/// @param text the characters to draw, or null to draw nothing
/// @param x column of the first character
/// @param y baseline row
/// @param fg colour of a set bit
/// @param bg colour of a clear bit
/// @param transparent colour that is not written
/// @param empty_height_rows rows drawn when the height byte is zero
/// @quirk A height of 1 to 255 draws that many rows and ignores
///     `empty_height_rows`. A height of zero does not end the rows: the
///     count steps down after a row and a zero wraps past the end, so
///     `empty_height_rows` chooses how many rows are drawn, and zero draws
///     none. The pen still advances by the glyph width.
/// @quirk A glyph width of zero draws 256 columns. The pen advances by that
///     width byte, so the next character starts in the same column, and the
///     next row starts one stride past the 256th column.
inline void draw(
    uint8_t* frame,
    uint32_t frame_size,
    FrameFields frame_fields,
    const uint8_t* font,
    FontFields font_fields,
    const char* text,
    int32_t x,
    int32_t y,
    uint8_t fg,
    uint8_t bg,
    uint8_t transparent,
    uint32_t empty_height_rows
) noexcept {
    if (frame == nullptr || font == nullptr || text == nullptr) {
        return;
    }
    const uint32_t pixels_end =
        static_cast<uint32_t>(frame_fields.pixels) + static_cast<uint32_t>(sizeof(void*));
    const uint32_t pitch_end = static_cast<uint32_t>(frame_fields.pitch) + sizeof(int32_t);
    if (pixels_end > frame_size || pitch_end > frame_size) {
        return;
    }
    uint8_t* pixels = nullptr;
    std::memcpy(&pixels, frame + frame_fields.pixels, sizeof(pixels));
    int32_t pitch = 0;
    std::memcpy(&pitch, frame + frame_fields.pitch, sizeof(pitch));
    if (pixels == nullptr) {
        return;
    }
    const uint8_t height_byte = font[font_fields.height];
    const uint32_t rows = height_byte == 0 ? empty_height_rows : height_byte;
    const auto baseline = static_cast<int8_t>(font[font_fields.baseline]);
    const uint8_t first = font[font_fields.first_code];
    uint8_t* pen = pixels + static_cast<std::ptrdiff_t>(y - baseline) * pitch + x;
    for (const auto* character = reinterpret_cast<const uint8_t*>(text);
         *character != 0 && *character != '\n';
         ++character) {
        if (*character < first || font_fields.offset_stride < 2) {
            continue;
        }
        const std::size_t slot =
            static_cast<std::size_t>(font_fields.offsets) +
            static_cast<std::size_t>(*character - first) * font_fields.offset_stride;
        const uint16_t glyph_at = static_cast<uint16_t>(font[slot] | (font[slot + 1] << 8));
        if (glyph_at == 0) {
            continue;
        }
        const uint8_t* glyph = font + glyph_at;
        const uint8_t width = *glyph++;
        if (rows != 0) {
            uint8_t* out = pen;
            uint8_t bits = 0;
            uint8_t bits_left = 1;
            for (uint32_t row = rows; row != 0; --row) {
                uint8_t column = width;
                do {
                    if (--bits_left == 0) {
                        bits = *glyph++;
                        bits_left = 8;
                    }
                    const uint8_t value = (bits & 0x80u) != 0 ? fg : bg;
                    bits = static_cast<uint8_t>(bits << 1);
                    if (value != transparent) {
                        *out = value;
                    }
                    ++out;
                } while (--column != 0);
                out += pitch - width;
            }
        }
        pen += width;
    }
}

} // namespace oa::present::drawing::glyph_raster
