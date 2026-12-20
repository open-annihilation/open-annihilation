// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Caption measurement, fitting, wrapping and alignment over a caller-supplied
// glyph source. Neither game's font record is built in.
#pragma once

#include "oa/base/text/line_break.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>
#include <string_view>

namespace oa::present::drawing {

/// Alignment of a span along one axis.
enum class SpanAlign : uint8_t {
    near,   ///< pinned to the start edge (left or top)
    centre, ///< centred inside the available extent
    far,    ///< pinned to the end edge (right or bottom)
};

/// Measured size of one caption line, in pixels.
struct CaptionExtent {
    int32_t width{};  ///< horizontal advance across the line
    int32_t height{}; ///< single-line height
};

/// One character of a shaped line: its byte slice and cumulative pen column.
struct GlyphEnd {
    std::size_t offset{}; ///< first byte of the character in the line
    std::size_t bytes{};  ///< byte count of the character
    int32_t end{};        ///< pen column after the character, from the line start
};

/// Where one row of a broken line lies in its text.
struct CaptionRow {
    std::size_t offset{}; ///< first byte of the row
    std::size_t bytes{};  ///< bytes of the row, excluding spaces broken at
};

/// Fit result for one newline-delimited line inside a pixel width.
struct LineFit {
    const char* end{}; ///< points at the terminating '\n' or '\0'
    int32_t count{};   ///< leading bytes whose advance stays strictly below the width
    int32_t width{};   ///< fitted advance, clamped to the width on overflow
};

/// Alignment and wrapping options for a boxed caption.
struct CaptionBoxStyle {
    SpanAlign horizontal{SpanAlign::centre}; ///< alignment along x
    SpanAlign vertical{SpanAlign::centre};   ///< alignment along y
    bool wrap{};                             ///< wrap at spaces into multiple lines
};

/// A font that reports per-character advances and a single-line height.
template <typename Source>
concept GlyphSource = requires(const Source& source, const char* at, bool include_end) {
    { source.advance_at(at, include_end) } -> std::convertible_to<int32_t>;
    { source.line_height() } -> std::convertible_to<int32_t>;
};

/// A glyph source that also reports wrap-scan advances and multi-line spacing.
template <typename Source>
concept WrappableGlyphSource =
    GlyphSource<Source> && requires(const Source& source, const char* at) {
        { source.wrap_advance_at(at) } -> std::convertible_to<int32_t>;
        { source.wrapped_line_spacing() } -> std::convertible_to<int32_t>;
    };

/// Returns a pen position after adding `step`, wrapping at 32 bits.
///
/// @param pen current pen coordinate, in pixels
/// @param step signed advance, in pixels
/// @return wrapped 32-bit sum
[[nodiscard]] constexpr int32_t advance_pen(int32_t pen, int32_t step) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(pen) + static_cast<uint32_t>(step));
}

/// Resolves edge-pin flags along one axis, giving the near edge priority over the far edge.
///
/// @param near_edge true to pin against the start edge
/// @param far_edge true to pin against the end edge when `near_edge` is false
/// @return resolved alignment
[[nodiscard]] constexpr SpanAlign resolve_span_align(bool near_edge, bool far_edge) noexcept {
    if (near_edge)
        return SpanAlign::near;
    return far_edge ? SpanAlign::far : SpanAlign::centre;
}

/// Places a span of `used` pixels inside `[start, start + extent)`.
///
/// @param start origin coordinate along the axis, in pixels
/// @param extent available span along the axis, in pixels
/// @param used measured span of the caption, in pixels
/// @param align alignment along the axis
/// @param clamp_far when true, a far-aligned span wider than `extent` aligns at `start`
/// @return placed coordinate, using 32-bit wrapping arithmetic
[[nodiscard]] constexpr int32_t align_span(
    int32_t start, int32_t extent, int32_t used, SpanAlign align, bool clamp_far = false
) noexcept {
    if (align == SpanAlign::near)
        return start;
    const auto spare =
        static_cast<int32_t>(static_cast<uint32_t>(extent) - static_cast<uint32_t>(used));
    if (align == SpanAlign::far)
        return advance_pen(start, clamp_far && spare < 0 ? 0 : spare);
    return advance_pen(start, spare / 2);
}

/// Measures a zero-terminated run using `source`, stopping at `'\0'` or `stop`.
///
/// @param source glyph source supplying character advances and line height
/// @param text zero-terminated text
/// @param stop optional extra stop byte (such as `'\n'`); `'\0'` stops only at the terminator
/// @return measured width and single-line height
template <GlyphSource Source>
[[nodiscard]] CaptionExtent
measure_caption(const Source& source, const char* text, char stop = '\0') {
    int32_t width = 0;
    for (; *text != '\0' && *text != stop; ++text)
        width = advance_pen(width, source.advance_at(text, false));
    return {width, source.line_height()};
}

/// Measures how many leading bytes of one `'\n'`-delimited line fit strictly below `width`.
///
/// Stops querying `source` once the accumulated advance reaches or exceeds
/// `width`, clamping the reported advance to `width` when a non-empty line
/// does not fit.
///
/// @param source glyph source supplying character advances
/// @param line start of the line, terminated by `'\n'` or `'\0'`
/// @param width available pixel width
/// @param include_end whether to include pair kerning with the following byte at line end
/// @return pointer to the line terminator, fitted byte count and fitted width
template <GlyphSource Source>
[[nodiscard]] LineFit
fit_caption_line(const Source& source, const char* line, int32_t width, bool include_end) {
    const char* end = line;
    int32_t count = 0;
    int32_t run = 0;
    for (; *end != '\0' && *end != '\n'; ++end) {
        if (run < width)
            run = advance_pen(run, source.advance_at(end, include_end));
        if (run < width)
            ++count;
        else
            run = width;
    }
    return {end, count, run};
}

/// Inserts `'\n'` over spaces in `text` so every line fits strictly below `width`.
///
/// @param source wrappable glyph source supplying wrap-scan advances
/// @param width available line width in pixels; values below 1 return 0
/// @param[in,out] text zero-terminated buffer overwritten in place; null returns 0
/// @return number of lines (1 for empty text), or 0 when arguments are invalid
///         or a word has no space to break on
template <WrappableGlyphSource Source>
[[nodiscard]] int32_t wrap_caption_in_place(const Source& source, int32_t width, char* text) {
    if (width < 1 || text == nullptr)
        return 0;
    if (*text == '\0')
        return 1;
    char* cursor = text;
    char* line_start = cursor;
    char* break_at = cursor;
    int32_t lines = 0;
    int32_t running = 0;
    for (;;) {
        running = advance_pen(running, source.wrap_advance_at(cursor));
        if (running < width) {
            if (*cursor == '\n') {
                running = 0;
                lines += 1;
            } else if (*cursor == ' ') {
                break_at = cursor;
            }
        } else if (break_at == line_start) {
            return 0;
        } else {
            running = 0;
            lines += 1;
            *break_at = '\n';
            cursor = break_at;
            line_start = break_at;
        }
        ++cursor;
        if (*cursor == '\0')
            break;
    }
    return lines + 1;
}

/// Computes the pixel height of a wrapped caption from its line count.
///
/// @param lines number of wrapped lines
/// @param line_height height of a single line, in pixels
/// @param line_spacing row step between wrapped lines, in pixels
/// @return `line_height` for one line, else `(lines - 1) * line_spacing + line_height`
[[nodiscard]] constexpr int32_t
wrapped_caption_height(int32_t lines, int32_t line_height, int32_t line_spacing) noexcept {
    if (lines == 1)
        return line_height;
    const auto extra = static_cast<int32_t>(
        static_cast<uint32_t>(line_spacing) *
        static_cast<uint32_t>(static_cast<uint32_t>(lines) - 1U)
    );
    return advance_pen(extra, line_height);
}

/// Maximum bytes copied into the scratch buffer by layout_caption_box,
/// including the terminating zero.
inline constexpr std::size_t caption_box_capacity = 768;

/// Lays out a caption inside a box and calls `emit(column, row, line, count)`
/// for every visible line.
///
/// Measures the full `text` first, optionally wraps a copy of at most
/// `caption_box_capacity - 1` bytes at spaces, aligns the block vertically and
/// each fitted line horizontally, and stops once the next line would extend
/// past `y + height`.
///
/// @param source wrappable glyph source
/// @param x left edge of the box, in pixels
/// @param y top edge of the box, in pixels
/// @param width box width, in pixels
/// @param height box height, in pixels
/// @param text zero-terminated caption
/// @param style alignment and wrap options
/// @param emit called as `emit(column, row, line, count)` for each line with `row >= y`
template <WrappableGlyphSource Source, typename Emit>
void layout_caption_box(
    const Source& source,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const char* text,
    CaptionBoxStyle style,
    Emit&& emit
) {
    char copy[caption_box_capacity]{};
    const std::size_t length = std::strlen(text);
    std::memcpy(copy, text, std::min(length, sizeof(copy) - 1));
    int32_t pitch = measure_caption(source, text).height;
    int32_t lines = 1;
    if (style.wrap) {
        lines = wrap_caption_in_place(source, width, copy);
        if (lines == 0)
            return;
        if (lines > 1)
            pitch = source.wrapped_line_spacing();
    }
    const auto used =
        static_cast<int32_t>(static_cast<uint32_t>(lines) * static_cast<uint32_t>(pitch));
    int32_t row = align_span(y, height, used, style.vertical);
    const char* line = copy;
    while (*line != '\0') {
        const LineFit fitted = fit_caption_line(source, line, width, true);
        if (row >= y) {
            const int32_t column = align_span(x, width, fitted.width, style.horizontal);
            emit(column, row, line, fitted.count);
        }
        row = advance_pen(row, pitch);
        if (*fitted.end == '\0' || advance_pen(row, pitch) > advance_pen(y, height))
            break;
        line = fitted.end + 1;
    }
}

/// Returns the byte length of the longest prefix of `glyphs` whose pen column
/// stays at or below `width`.
///
/// @param glyphs cumulative pen columns per character, in order
/// @param width available width, in pixels
/// @return bytes of the whole characters that fit
[[nodiscard]] inline std::size_t
fit_glyph_prefix(std::span<const GlyphEnd> glyphs, int32_t width) noexcept {
    std::size_t fitted = 0;
    for (const GlyphEnd& glyph : glyphs) {
        if (glyph.end > width)
            break;
        fitted = glyph.offset + glyph.bytes;
    }
    return fitted;
}

/// Returns the starting byte offset of the longest suffix of `glyphs` whose
/// pen span stays at or below `width`.
///
/// @param glyphs cumulative pen columns per character, in order
/// @param width available width, in pixels
/// @return byte offset of the first whole character that fits with all after
///         it; the last character's offset when none fits; 0 when empty
[[nodiscard]] inline std::size_t
fit_glyph_tail(std::span<const GlyphEnd> glyphs, int32_t width) noexcept {
    if (glyphs.empty())
        return 0;
    const int32_t end = glyphs.back().end;
    for (std::size_t index = 0; index < glyphs.size(); ++index) {
        const int32_t start = index == 0 ? 0 : glyphs[index - 1].end;
        if (end - start <= width)
            return glyphs[index].offset;
    }
    return glyphs.back().offset;
}

/// Breaks `text` into rows no wider than `width` using `oa::base::text::first_row`
/// over the cumulative pen columns in `glyphs`, invoking `emit` for each row.
///
/// @param text UTF-8 line text
/// @param glyphs cumulative pen columns matching `text`'s characters, in order
/// @param width available row width, in pixels
/// @param emit called with each CaptionRow in order
template <typename Emit>
void wrap_glyph_rows(
    std::string_view text, std::span<const GlyphEnd> glyphs, int32_t width, Emit&& emit
) {
    std::size_t offset = 0;
    while (offset < text.size()) {
        const auto first = std::lower_bound(
            glyphs.begin(), glyphs.end(), offset, [](const GlyphEnd& glyph, std::size_t at) {
                return glyph.offset < at;
            }
        );
        const int32_t start = first == glyphs.begin() ? 0 : std::prev(first)->end;
        const auto row =
            oa::base::text::first_row(text.substr(offset), [&](std::string_view start_of_row) {
                const std::size_t ends = offset + start_of_row.size();
                const auto last = std::lower_bound(
                    first, glyphs.end(), ends, [](const GlyphEnd& glyph, std::size_t at) {
                        return glyph.offset + glyph.bytes < at;
                    }
                );
                return last == glyphs.end() || last->end - start <= width;
            });
        emit(CaptionRow{offset, row.bytes});
        offset += row.next;
    }
}

} // namespace oa::present::drawing
