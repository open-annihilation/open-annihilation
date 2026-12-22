// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Single-line text from a 1-bit FNT font on an indexed surface.
#pragma once

#include "oa/base/geometry.hpp"
#include "oa/base/text.hpp"
#include "oa/present/drawing/caption_layout.hpp"
#include "oa/present/drawing/copy.hpp"
#include "oa/present/drawing/glyph_raster.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::present::drawing {

/// Height, signed baseline, first code and the little-endian glyph table.
inline constexpr glyph_raster::FontFields fnt_fields{0, 2, 3, 4, 2};

/// Character advances and line height in a 1-bit FNT font.
struct FntGlyphSource {
    const uint8_t* font{}; ///< non-null font bytes

    /// @param at current byte in the zero-terminated text
    /// @return glyph width in pixels, zero for a missing character
    [[nodiscard]] int32_t advance_at(const char* at, bool) const noexcept {
        const auto byte = static_cast<uint8_t>(*at);
        const uint8_t first = font[fnt_fields.first_code];
        if (byte < first)
            return 0;
        const std::size_t slot =
            fnt_fields.offsets + static_cast<std::size_t>(byte - first) * fnt_fields.offset_stride;
        const uint16_t glyph = static_cast<uint16_t>(font[slot] | (font[slot + 1] << 8));
        return glyph != 0 ? font[glyph] : 0;
    }

    /// @return the height of one line in pixels
    [[nodiscard]] int32_t line_height() const noexcept { return font[fnt_fields.height]; }
};

static_assert(GlyphSource<FntGlyphSource>);

/// Sets the two display colours independently.
/// @param[in,out] display current text settings
/// @param color ink for set bits, or -1 to keep it
/// @param background ink for clear bits, or -1 to keep it
template <typename Display>
void set_text_colors(Display& display, int32_t color, int32_t background) noexcept {
    constexpr int32_t keep = -1;
    if (color != keep)
        display.text_color = color;
    if (background != keep)
        display.text_background = background;
}

/// Measures the first line of text.
/// @param font FNT bytes
/// @param text zero-terminated character codes
/// @return width in pixels, zero if either argument is null
[[nodiscard]] inline int32_t measure_text_width(const uint8_t* font, const char* text) noexcept {
    if (text == nullptr || font == nullptr)
        return 0;
    return measure_caption(FntGlyphSource{font}, text, '\n').width;
}

/// Draws one line without clipping.
/// @param plane destination pixels and row stride
/// @param font FNT bytes
/// @param text zero-terminated character codes
/// @param x first column
/// @param y baseline row
/// @param fg colour of set bits
/// @param bg colour of clear bits
/// @param transparent colour to skip
inline void draw_font_text(
    Plane<uint8_t> plane,
    const uint8_t* font,
    const char* text,
    int32_t x,
    int32_t y,
    uint8_t fg,
    uint8_t bg,
    uint8_t transparent
) noexcept {
    constexpr glyph_raster::FrameFields fields{
        offsetof(Plane<uint8_t>, pixels), offsetof(Plane<uint8_t>, pitch)
    };
    glyph_raster::draw(
        reinterpret_cast<uint8_t*>(&plane),
        sizeof(plane),
        fields,
        font,
        fnt_fields,
        text,
        x,
        y,
        fg,
        bg,
        transparent,
        0
    );
}

/// Draws only when both corners of the fitted text box lie inside the clip.
/// @param access reads the surface's clip and pixel plane
/// @param surface destination surface
/// @param display current text colours
/// @param font selected FNT bytes
/// @param text zero-terminated character codes
/// @param x first column
/// @param y baseline row
/// @param max_width pixel width limit, or -1 for an unlimited line
/// @param measure measures the first line after each cut
/// @quirk Only over-wide text takes the 299-byte copy. Its last byte is
///        removed before the copy is measured, even if the copy already fits.
template <typename Access, typename Display, typename Measure>
void draw_text(
    const Access& access,
    const typename Access::Surface& surface,
    const Display& display,
    const uint8_t* font,
    const char* text,
    int32_t x,
    int32_t y,
    int32_t max_width,
    Measure measure
) noexcept {
    constexpr int32_t unbounded = -1;
    constexpr std::size_t capacity = 299;
    int32_t width = measure(font, text);
    char trimmed[capacity + 1];
    if (max_width != unbounded && max_width < width) {
        base::text::copy_padded(trimmed, text, capacity);
        trimmed[capacity] = 0;
        text = trimmed;
        for (std::size_t length = std::strlen(trimmed); length != 0 && max_width < width;) {
            trimmed[--length] = 0;
            if (length == 0)
                break;
            width = measure(font, trimmed);
        }
    }
    const Rect32 box{
        x, y, advance_pen(x, width), advance_pen(y, FntGlyphSource{font}.line_height())
    };
    const auto clip = access.clip(surface);
    const Rect32 bounds{clip.x1, clip.y1, clip.x2, clip.y2};
    if (base::geometry::rect_contains_rect(&box, &bounds)) {
        draw_font_text(
            plane_of(access, surface),
            font,
            text,
            x,
            y,
            static_cast<uint8_t>(display.text_color),
            static_cast<uint8_t>(display.text_background),
            static_cast<uint8_t>(display.text_transparent)
        );
    }
}

} // namespace oa::present::drawing
