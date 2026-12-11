// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mini windows (mini_window.hpp). Every part is drawn with blends, which
// leave the text-fit records of a build with checks alone, so a screen of
// many small panels costs no more there than the fills it had.

#include "oa/ui/kit/mini_window.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::kit {
namespace {

/// A blend's opacity that lays the colour on whole, in 256ths.
constexpr uint32_t kSolid = 256;
/// The glyphs' size inside a title bar button, in points: a minus, a plus
/// and a cross are drawn in a square this wide.
constexpr int32_t kGlyphSide = 5;
/// A swatch's side before a title, in points.
constexpr int32_t kSwatchSide = 6;
/// Points between a title's swatch and its words.
constexpr int32_t kSwatchGap = 3;
/// The caret's room at a section header's left, in points.
constexpr int32_t kCaretRoom = 10;
/// The least height of a scroll thumb, in points.
constexpr int32_t kLeastThumb = 4;
/// How far the scroll thumb's colour leans from the face to the quiet text,
/// in 256ths.
constexpr uint32_t kThumbShare = 110;
/// A hover tip's line's room, in points: its widest, less its insets.
constexpr int32_t kTipLineWidth = mini_tip_most_width - 2 * mini_inset;
/// How far a button that is on leans to the accent under the pointer, in 256ths.
constexpr uint32_t kOnHoverShare = 64;
/// How far a quiet button's words lean from the face to the quiet text, in
/// 256ths: dimmer than the quiet text, still readable.
constexpr uint32_t kDimShare = 150;

/// Returns the right edge of a rectangle.
///
/// @param rect the rectangle
/// @return its left plus its width
constexpr int32_t right_of(const Rect& rect) noexcept {
    return rect.x + rect.width;
}

/// Returns the bottom edge of a rectangle.
///
/// @param rect the rectangle
/// @return its top plus its height
constexpr int32_t bottom_of(const Rect& rect) noexcept {
    return rect.y + rect.height;
}

/// Lays a colour on whole over a rectangle, as a blend.
///
/// @param canvas where it is drawn
/// @param rect the rectangle, in points
/// @param ink the colour
void lay(const Canvas& canvas, const Rect& rect, Colour ink) {
    if (rect.width > 0 && rect.height > 0)
        blend_rect(canvas, rect, ink, kSolid);
}

/// Blends a colour over a rectangle whose corners are cut by a radius of
/// mini_radius points: two rows shortened at the top and the bottom.
///
/// @param canvas where it is drawn
/// @param rect the rectangle, in points
/// @param ink the colour
/// @param opacity its share, in 256ths
void blend_notched(const Canvas& canvas, const Rect& rect, Colour ink, uint32_t opacity) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    if (rect.width < 2 * mini_radius + 1 || rect.height < 2 * mini_radius + 1) {
        blend_rect(canvas, rect, ink, opacity);
        return;
    }
    const int32_t bottom = bottom_of(rect);
    blend_rect(canvas, {rect.x + 2, rect.y, rect.width - 4, 1}, ink, opacity);
    blend_rect(canvas, {rect.x + 1, rect.y + 1, rect.width - 2, 1}, ink, opacity);
    blend_rect(canvas, {rect.x, rect.y + 2, rect.width, rect.height - 4}, ink, opacity);
    blend_rect(canvas, {rect.x + 1, bottom - 2, rect.width - 2, 1}, ink, opacity);
    blend_rect(canvas, {rect.x + 2, bottom - 1, rect.width - 4, 1}, ink, opacity);
}

/// Lays a colour on whole over a rectangle whose top corners are cut by a
/// radius of mini_radius points; its bottom corners stay square.
///
/// @param canvas where it is drawn
/// @param rect the rectangle, in points
/// @param ink the colour
void lay_top_notched(const Canvas& canvas, const Rect& rect, Colour ink) {
    if (rect.width < 2 * mini_radius + 1 || rect.height < mini_radius + 1) {
        lay(canvas, rect, ink);
        return;
    }
    lay(canvas, {rect.x + 2, rect.y, rect.width - 4, 1}, ink);
    lay(canvas, {rect.x + 1, rect.y + 1, rect.width - 2, 1}, ink);
    lay(canvas, {rect.x, rect.y + 2, rect.width, rect.height - 2}, ink);
}

/// Draws a one-point edge round a rectangle whose corners are cut by a
/// radius of mini_radius points.
///
/// @param canvas where it is drawn
/// @param rect the rectangle, in points
/// @param ink the edge's colour
void edge_notched(const Canvas& canvas, const Rect& rect, Colour ink) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    if (rect.width < 2 * mini_radius + 1 || rect.height < 2 * mini_radius + 1) {
        lay(canvas, {rect.x, rect.y, rect.width, 1}, ink);
        lay(canvas, {rect.x, bottom_of(rect) - 1, rect.width, 1}, ink);
        lay(canvas, {rect.x, rect.y, 1, rect.height}, ink);
        lay(canvas, {right_of(rect) - 1, rect.y, 1, rect.height}, ink);
        return;
    }
    const int32_t right = right_of(rect);
    const int32_t bottom = bottom_of(rect);
    lay(canvas, {rect.x + 2, rect.y, rect.width - 4, 1}, ink);
    lay(canvas, {rect.x + 2, bottom - 1, rect.width - 4, 1}, ink);
    lay(canvas, {rect.x, rect.y + 2, 1, rect.height - 4}, ink);
    lay(canvas, {right - 1, rect.y + 2, 1, rect.height - 4}, ink);
    lay(canvas, {rect.x + 1, rect.y + 1, 1, 1}, ink);
    lay(canvas, {right - 2, rect.y + 1, 1, 1}, ink);
    lay(canvas, {rect.x + 1, bottom - 2, 1, 1}, ink);
    lay(canvas, {right - 2, bottom - 2, 1, 1}, ink);
}

/// Draws a square edge round a rectangle.
///
/// @param canvas where it is drawn
/// @param rect the rectangle, in points
/// @param ink the edge's colour
void edge_square(const Canvas& canvas, const Rect& rect, Colour ink) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    lay(canvas, {rect.x, rect.y, rect.width, 1}, ink);
    lay(canvas, {rect.x, bottom_of(rect) - 1, rect.width, 1}, ink);
    lay(canvas, {rect.x, rect.y + 1, 1, rect.height - 2}, ink);
    lay(canvas, {right_of(rect) - 1, rect.y + 1, 1, rect.height - 2}, ink);
}

/// What a title bar button shows.
enum class TitleGlyph : uint8_t {
    minus, ///< collapse
    plus,  ///< show again
    cross, ///< close
};

/// Draws a title bar button: its edge, its face while hovered, and its glyph.
///
/// @param canvas where it is drawn
/// @param rect the button, in points
/// @param glyph what it shows
/// @param hovered the pointer is over it
void draw_title_button(const Canvas& canvas, const Rect& rect, TitleGlyph glyph, bool hovered) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    if (hovered)
        blend_notched(canvas, rect, mini_colour::hover, kSolid);
    edge_notched(canvas, rect, hovered ? mini_colour::muted : mini_colour::edge);
    const Colour ink = hovered ? mini_colour::text : mini_colour::muted;
    const int32_t left = rect.x + (rect.width - kGlyphSide) / 2;
    const int32_t top = rect.y + (rect.height - kGlyphSide) / 2;
    const int32_t middle = kGlyphSide / 2;
    switch (glyph) {
    case TitleGlyph::plus:
        lay(canvas, {left + middle, top, 1, kGlyphSide}, ink);
        [[fallthrough]];
    case TitleGlyph::minus:
        lay(canvas, {left, top + middle, kGlyphSide, 1}, ink);
        break;
    case TitleGlyph::cross:
        for (int32_t step = 0; step < kGlyphSide; ++step) {
            lay(canvas, {left + step, top + step, 1, 1}, ink);
            if (step != middle)
                lay(canvas, {left + kGlyphSide - 1 - step, top + step, 1, 1}, ink);
        }
        break;
    }
}

/// Draws the grip: two columns of three dots, centred in its room.
///
/// @param canvas where it is drawn
/// @param rect the grip's room, in points
/// @param hovered the pointer is over it
void draw_grip(const Canvas& canvas, const Rect& rect, bool hovered) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    const Colour ink = hovered ? mini_colour::text : mini_colour::muted;
    const int32_t left = rect.x + (rect.width - 3) / 2;
    const int32_t top = rect.y + (rect.height - 5) / 2;
    for (int32_t row = 0; row < 3; ++row)
        for (int32_t column = 0; column < 2; ++column)
            lay(canvas, {left + column * 2, top + row * 2, 1, 1}, ink);
}

/// Draws the resize grip: three short diagonals of dots in its corner.
///
/// @param canvas where it is drawn
/// @param rect the grip's room, in points
/// @param hovered the pointer is over it
void draw_resize_grip(const Canvas& canvas, const Rect& rect, bool hovered) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    const Colour ink = hovered ? mini_colour::text : mini_colour::muted;
    const int32_t right = right_of(rect) - 2;
    const int32_t bottom = bottom_of(rect) - 2;
    for (int32_t row = 0; row < 3; ++row)
        for (int32_t column = 0; column <= row; ++column)
            lay(canvas, {right - column * 2, bottom - (row - column) * 2, 1, 1}, ink);
}

/// Returns a text's width in the small font as the canvas draws it, with
/// tracking after each character but the last.
///
/// @param canvas the canvas
/// @param text the text
/// @param tracking extra points a character
/// @return the width, in points
int32_t tracked(const Canvas& canvas, std::string_view text, int32_t tracking) {
    // A tracked line is measured as it is drawn: in the modern look, in
    // the tracked type.
    if (tracking != 0 && canvas.fonts != nullptr)
        return std::max(
            tracked_width(*canvas.fonts, FontRole::small, text, tracking),
            measure_text(canvas, FontRole::small, text)
        );
    const int32_t width = measure_text(canvas, FontRole::small, text);
    const auto characters = static_cast<int32_t>(character_count(text));
    return width + (characters > 1 ? tracking * (characters - 1) : 0);
}

} // namespace

MiniWindowParts
mini_window_parts(const Rect& frame, const MiniWindowSpec& spec, bool collapsed) noexcept {
    MiniWindowParts parts;
    parts.frame = frame;
    if (frame.width <= 0 || frame.height <= 0)
        return parts;
    const int32_t bar = std::min(mini_title_height, frame.height);
    if (collapsed)
        parts.frame.height = bar;
    parts.title_bar = {frame.x, frame.y, frame.width, bar};
    const int32_t button_top = frame.y + (bar - mini_button_side) / 2;
    int32_t right = right_of(frame) - mini_button_gap;
    if (spec.closable) {
        right -= mini_button_side;
        parts.close = {right, button_top, mini_button_side, mini_button_side};
        right -= mini_button_gap;
    }
    if (spec.collapsible) {
        right -= mini_button_side;
        parts.collapse = {right, button_top, mini_button_side, mini_button_side};
        right -= mini_button_gap;
    }
    int32_t left = frame.x + mini_inset;
    if (spec.movable) {
        parts.grip = {frame.x + 1, frame.y, mini_grip_width, bar};
        left = right_of(parts.grip) + 1;
    }
    parts.title = {left, frame.y, std::max(right - left, int32_t{0}), bar};
    if (collapsed)
        return parts;
    const int32_t foot = spec.resizable ? mini_foot_height : 0;
    const int32_t body_top = frame.y + bar;
    parts.body = {
        frame.x + 1,
        body_top,
        std::max(frame.width - 2, int32_t{0}),
        std::max(bottom_of(frame) - 1 - foot - body_top, int32_t{0})
    };
    if (spec.resizable) {
        parts.foot = {frame.x + 1, bottom_of(parts.body), parts.body.width, foot};
        parts.resize = {right_of(frame) - 1 - foot, bottom_of(parts.body), foot, foot};
    }
    return parts;
}

void draw_mini_window(
    const Canvas& canvas, const MiniWindowParts& parts, const MiniWindowLook& look
) {
    const Rect& frame = parts.frame;
    if (frame.width <= 0 || frame.height <= 0)
        return;
    // A floating window's shadow: two bands below and to the right.
    if (look.floating) {
        blend_rect(
            canvas,
            {frame.x + 2, bottom_of(frame), frame.width, 2},
            mini_colour::shadow,
            mini_colour::shadow_opacity
        );
        blend_rect(
            canvas,
            {right_of(frame), frame.y + 2, 2, frame.height},
            mini_colour::shadow,
            mini_colour::shadow_opacity
        );
        blend_rect(
            canvas,
            {frame.x + 3, bottom_of(frame) + 2, frame.width, 1},
            mini_colour::shadow,
            mini_colour::shadow_opacity / 2
        );
        blend_rect(
            canvas,
            {right_of(frame) + 2, frame.y + 3, 1, frame.height},
            mini_colour::shadow,
            mini_colour::shadow_opacity / 2
        );
    }
    blend_notched(canvas, frame, mini_colour::face, mini_colour::face_opacity);

    // The title bar: its strip, and a rule under it while the body shows.
    const Rect& bar = parts.title_bar;
    if (look.collapsed || parts.body.height <= 0) {
        blend_notched(canvas, bar, mini_colour::strip, kSolid);
    } else {
        lay_top_notched(canvas, bar, mini_colour::strip);
        lay(canvas, {bar.x + 1, bottom_of(bar) - 1, bar.width - 2, 1}, mini_colour::edge);
    }
    draw_grip(canvas, parts.grip, look.grip_hovered || look.dragged);

    Rect words = parts.title;
    if (look.swatch && words.width > kSwatchSide) {
        lay(canvas,
            {words.x, words.y + (words.height - kSwatchSide) / 2, kSwatchSide, kSwatchSide},
            *look.swatch);
        words.x += kSwatchSide + kSwatchGap;
        words.width -= kSwatchSide + kSwatchGap;
    }
    if (!look.title.empty() && words.width > 0) {
        const int32_t tracking = look.capitals ? mini_title_tracking : 0;
        const std::string shown = mini_fit(
            canvas, look.capitals ? mini_capitals(look.title) : look.title, words.width, tracking
        );
        box_text(
            clipped(canvas, words),
            FontRole::small,
            shown,
            words,
            Align::left,
            look.title_ink.value_or(look.capitals ? mini_colour::muted : mini_colour::text),
            tracking
        );
    }
    draw_title_button(
        canvas,
        parts.collapse,
        look.collapsed ? TitleGlyph::plus : TitleGlyph::minus,
        look.collapse_hovered
    );
    draw_title_button(canvas, parts.close, TitleGlyph::cross, look.close_hovered);
    if (parts.foot.height > 0)
        draw_resize_grip(canvas, parts.resize, look.resize_hovered || look.dragged);
    edge_notched(canvas, frame, look.dragged ? mini_colour::accent_edge : mini_colour::edge);
}

void draw_mini_section(const Canvas& canvas, const Rect& header, const MiniSectionLook& look) {
    if (header.width <= 0 || header.height <= 0)
        return;
    lay(canvas, header, look.hovered ? mini_colour::hover : mini_colour::strip);
    edge_square(canvas, header, mini_colour::edge);
    // The caret: down while the rows show, right while they are hidden.
    const int32_t middle_x = header.x + kCaretRoom / 2;
    const int32_t middle_y = header.y + header.height / 2;
    const Colour caret = mini_colour::accent_light;
    if (look.collapsed) {
        lay(canvas, {middle_x - 1, middle_y - 2, 1, 5}, caret);
        lay(canvas, {middle_x, middle_y - 1, 1, 3}, caret);
        lay(canvas, {middle_x + 1, middle_y, 1, 1}, caret);
    } else {
        lay(canvas, {middle_x - 2, middle_y - 1, 5, 1}, caret);
        lay(canvas, {middle_x - 1, middle_y, 3, 1}, caret);
        lay(canvas, {middle_x, middle_y + 1, 1, 1}, caret);
    }
    int32_t count_width = 0;
    if (!look.count.empty()) {
        count_width = measure_text(canvas, FontRole::small, look.count) + mini_inset;
        const Rect count{
            right_of(header) - count_width - mini_inset, header.y, count_width, header.height
        };
        box_text(
            clipped(canvas, count),
            FontRole::small,
            look.count,
            count,
            Align::right,
            mini_colour::muted
        );
    }
    const Rect words{
        header.x + kCaretRoom,
        header.y,
        std::max(header.width - kCaretRoom - count_width - 2 * mini_inset, int32_t{0}),
        header.height
    };
    if (words.width > 0 && !look.title.empty())
        box_text(
            clipped(canvas, words),
            FontRole::small,
            mini_fit(canvas, mini_capitals(look.title), words.width, mini_title_tracking),
            words,
            Align::left,
            look.hovered ? mini_colour::text : mini_colour::muted,
            mini_title_tracking
        );
}

void draw_mini_section_body(const Canvas& canvas, const Rect& body) {
    if (body.width <= 0 || body.height <= 0)
        return;
    lay(canvas, body, mini_colour::well);
    lay(canvas, {body.x, body.y, 1, body.height}, mini_colour::edge);
    lay(canvas, {right_of(body) - 1, body.y, 1, body.height}, mini_colour::edge);
    lay(canvas, {body.x, bottom_of(body) - 1, body.width, 1}, mini_colour::edge);
}

void draw_mini_button(const Canvas& canvas, const Rect& rect, const MiniButtonLook& look) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    Colour face = mini_colour::raised;
    Colour edge = mini_colour::edge;
    Colour ink = mini_colour::muted;
    if (!look.enabled) {
        ink = mixed(mini_colour::muted, mini_colour::face, kDimShare);
    } else if (look.on) {
        face = look.hovered ? mixed(mini_colour::accent, mini_colour::hover, kOnHoverShare)
                            : mini_colour::accent_tint;
        edge = mini_colour::accent_edge;
        ink = mini_colour::text;
    } else if (look.hovered) {
        face = mini_colour::hover;
        edge = mini_colour::muted;
        ink = mini_colour::text;
    }
    if (look.enabled)
        blend_notched(canvas, rect, face, kSolid);
    edge_notched(canvas, rect, edge);
    if (look.underline)
        lay(canvas, {rect.x + 2, bottom_of(rect) - 2, rect.width - 4, 1}, *look.underline);
    const Rect words{rect.x + 1, rect.y, rect.width - 2, rect.height};
    if (!look.text.empty() && words.width > 0)
        box_text(
            clipped(canvas, words),
            FontRole::small,
            mini_fit(canvas, look.text, words.width),
            words,
            Align::centre,
            ink
        );
}

void draw_mini_field(
    const Canvas& canvas, const Rect& rect, std::string_view text, bool focused, bool selected
) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    blend_notched(canvas, rect, mini_colour::well, kSolid);
    edge_notched(canvas, rect, focused ? mini_colour::accent : mini_colour::edge);
    const Rect inside{rect.x + mini_inset, rect.y, rect.width - 2 * mini_inset, rect.height};
    if (inside.width <= 0)
        return;
    const int32_t width = std::min(measure_text(canvas, FontRole::small, text), inside.width);
    if (selected && !text.empty())
        lay(canvas, {inside.x, rect.y + 2, width + 1, rect.height - 4}, mini_colour::accent_tint);
    if (!text.empty())
        box_text(
            clipped(canvas, inside), FontRole::small, text, inside, Align::left, mini_colour::text
        );
    if (focused && !selected) {
        const int32_t caret = std::min(inside.x + width + 1, right_of(inside) - 1);
        lay(canvas, {caret, rect.y + 2, 1, rect.height - 4}, mini_colour::text);
    }
}

void draw_mini_scroll(
    const Canvas& canvas, const Rect& track, std::size_t first, std::size_t shown, std::size_t total
) {
    if (track.width <= 0 || track.height <= 0 || total == 0 || shown >= total)
        return;
    const auto room = static_cast<int64_t>(track.height);
    const int64_t thumb = std::max<int64_t>(
        kLeastThumb, room * static_cast<int64_t>(shown) / static_cast<int64_t>(total)
    );
    const auto beyond = static_cast<int64_t>(total - shown);
    const int64_t along =
        (room - thumb) * static_cast<int64_t>(std::min<std::size_t>(first, total - shown)) / beyond;
    lay(canvas,
        {right_of(track) - mini_scroll_width,
         track.y + static_cast<int32_t>(along),
         mini_scroll_width,
         static_cast<int32_t>(std::min(thumb, room))},
        mixed(mini_colour::muted, mini_colour::face, kThumbShare));
}

std::string mini_capitals(std::string_view text) {
    std::string capitals(text);
    for (char& letter : capitals)
        if (letter >= 'a' && letter <= 'z')
            letter = static_cast<char>(letter - 'a' + 'A');
    return capitals;
}

std::string mini_fit(const Canvas& canvas, std::string_view text, int32_t width, int32_t tracking) {
    if (tracked(canvas, text, tracking) <= width)
        return std::string(text);
    return fit(text, width, [&canvas, tracking](std::string_view part) {
        return tracked(canvas, part, tracking);
    });
}

std::vector<std::string> mini_tip_lines(const Measure& measure, std::string_view text) {
    WrapRules rules;
    rules.newlines = true;
    rules.most_lines = mini_tip_most_lines;
    rules.shorten_last = [&measure](std::string_view last) {
        return fit(std::string(last) + std::string(ellipsis), kTipLineWidth, measure);
    };
    return wrap(text, kTipLineWidth, measure, rules);
}

Rect mini_tip_rect(const Rect& room, Point at, Point size) noexcept {
    int32_t x = at.x + mini_tip_offset;
    int32_t y = at.y + mini_tip_offset;
    if (x + size.x > right_of(room))
        x = at.x - mini_tip_offset - size.x;
    if (y + size.y > bottom_of(room))
        y = at.y - mini_tip_offset - size.y;
    x = std::clamp(x, room.x, std::max(room.x, right_of(room) - size.x));
    y = std::clamp(y, room.y, std::max(room.y, bottom_of(room) - size.y));
    return {x, y, size.x, size.y};
}

Point mini_tip_size(
    const Measure& measure, std::span<const std::string> lines, int32_t row_height
) {
    int32_t widest = 0;
    for (const std::string& line : lines)
        widest = std::max(widest, measure(line));
    return {
        widest + 2 * mini_inset + 2,
        static_cast<int32_t>(lines.size()) * row_height + 2 * mini_inset
    };
}

void draw_mini_tip(
    const Canvas& canvas, const Rect& rect, std::span<const std::string> lines, int32_t row_height
) {
    if (rect.width <= 0 || rect.height <= 0 || lines.empty())
        return;
    blend_rect(
        canvas,
        {rect.x + 1, bottom_of(rect), rect.width, 1},
        mini_colour::shadow,
        mini_colour::shadow_opacity
    );
    blend_notched(canvas, rect, mini_colour::strip, kSolid);
    edge_notched(canvas, rect, mini_colour::muted);
    int32_t row = rect.y + mini_inset;
    const Canvas inside = clipped(canvas, rect);
    for (const std::string& line : lines) {
        box_text(
            inside,
            FontRole::small,
            line,
            {rect.x + mini_inset + 1, row, rect.width - 2 * mini_inset - 1, row_height},
            Align::left,
            mini_colour::text
        );
        row += row_height;
    }
}

} // namespace oa::ui::kit
