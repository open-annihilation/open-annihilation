// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mini windows (mini_window.hpp), in the kit's tokens and fonts. The window's
// face, band, edges and tip are drawn with blends, a rounded corner from the
// kit's own rounded rectangle clipped to its quarter, so a large window
// costs no more than its rectangles and leaves a build with checks' text-fit
// records alone; the controls in it are the kit's own.

#include "oa/ui/kit/mini_window.hpp"

#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/looks.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::kit {
namespace {

/// A blend's opacity that lays the colour on whole, in 256ths.
constexpr uint32_t kSolid = 256;
/// A swatch's side before a title, in points.
constexpr int32_t kSwatchSide = 8;
/// The caret's room at a section header's left, in points.
constexpr int32_t kCaretRoom = 10;
/// A character's width when no fonts measure it, in points.
constexpr int32_t kCharacterGuess = 6;
/// How dark a floating window's shadow is, in 256ths: the inner band; the
/// outer band is half.
constexpr uint32_t kShadowOpacity = 96;
/// How far the accent tints a selected text in a field, in 256ths: the
/// focused field's soft ring's share.
constexpr uint32_t kSelectedTint = field_ring_tint;
/// The inset of a title band button's mark, in points: the kit's close mark's.
constexpr int32_t kMarkInset = 2;
/// A hover tip's line's room, in points: its widest, less the hover card's padding.
constexpr int32_t kTipLineWidth = mini_tip_most_width - 2 * compact_metrics.hover_card_padding;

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

/// Which corners of a rectangle are rounded.
enum class Rounded : uint8_t {
    all, ///< the four
    top, ///< the top two; the bottom ones stay square
};

/// Blends a colour over a rectangle whose corners are rounded by a radius:
/// the straight runs as plain blends, each corner as the kit's rounded
/// rectangle twice the radius across, clipped to its quarter.
///
/// @param canvas where it is drawn
/// @param rect the rectangle, in points
/// @param radius the corners' radius, in points
/// @param ink the colour
/// @param opacity its share, in 256ths
/// @param rounded which corners are rounded
void blend_rounded(
    const Canvas& canvas,
    const Rect& rect,
    int32_t radius,
    Colour ink,
    uint32_t opacity,
    Rounded rounded = Rounded::all
) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    const bool bottom_round = rounded == Rounded::all;
    const int32_t corner =
        std::min({radius, rect.width / 2, bottom_round ? rect.height / 2 : rect.height});
    if (corner <= 0) {
        blend_rect(canvas, rect, ink, opacity);
        return;
    }
    const int32_t right = right_of(rect);
    const int32_t bottom = bottom_of(rect);
    const int32_t lower = bottom_round ? corner : 0;
    const auto run = [&](const Rect& part) {
        if (part.width > 0 && part.height > 0)
            blend_rect(canvas, part, ink, opacity);
    };
    run({rect.x + corner, rect.y, rect.width - 2 * corner, corner});
    run({rect.x, rect.y + corner, rect.width, rect.height - corner - lower});
    if (bottom_round)
        run({rect.x + corner, bottom - corner, rect.width - 2 * corner, corner});
    const auto quarter = [&](const Rect& part, Point square) {
        blend_corner_rect(
            clipped(canvas, part),
            {square.x, square.y, 2 * corner, 2 * corner},
            corner,
            ink,
            opacity
        );
    };
    quarter({rect.x, rect.y, corner, corner}, {rect.x, rect.y});
    quarter({right - corner, rect.y, corner, corner}, {right - 2 * corner, rect.y});
    if (bottom_round) {
        quarter({rect.x, bottom - corner, corner, corner}, {rect.x, bottom - 2 * corner});
        quarter(
            {right - corner, bottom - corner, corner, corner},
            {right - 2 * corner, bottom - 2 * corner}
        );
    }
}

/// Draws a one-point edge round a rectangle whose corners are rounded by a
/// radius: the straight runs as plain blends, each corner as the kit's
/// rounded outline twice the radius across, clipped to its quarter.
///
/// @param canvas where it is drawn
/// @param rect the rectangle, in points
/// @param radius the corners' radius, in points
/// @param ink the edge's colour
void edge_rounded(const Canvas& canvas, const Rect& rect, int32_t radius, Colour ink) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    const int32_t corner = std::min({radius, rect.width / 2, rect.height / 2});
    const int32_t right = right_of(rect);
    const int32_t bottom = bottom_of(rect);
    lay(canvas, {rect.x + corner, rect.y, rect.width - 2 * corner, 1}, ink);
    lay(canvas, {rect.x + corner, bottom - 1, rect.width - 2 * corner, 1}, ink);
    lay(canvas, {rect.x, rect.y + corner, 1, rect.height - 2 * corner}, ink);
    lay(canvas, {right - 1, rect.y + corner, 1, rect.height - 2 * corner}, ink);
    if (corner <= 0)
        return;
    const auto quarter = [&](const Rect& part, Point square) {
        outline_corner_rect(
            clipped(canvas, part), {square.x, square.y, 2 * corner, 2 * corner}, corner, ink
        );
    };
    quarter({rect.x, rect.y, corner, corner}, {rect.x, rect.y});
    quarter({right - corner, rect.y, corner, corner}, {right - 2 * corner, rect.y});
    quarter({rect.x, bottom - corner, corner, corner}, {rect.x, bottom - 2 * corner});
    quarter(
        {right - corner, bottom - corner, corner, corner}, {right - 2 * corner, bottom - 2 * corner}
    );
}

/// What a title band button shows.
enum class TitleGlyph : uint8_t {
    minus, ///< collapse
    plus,  ///< show again
};

/// Draws the collapse button on the close mark's ground: no face at rest and
/// the hover surface under the pointer, inside the control border (lighter
/// under the pointer), and a minus or a plus in the text colour, as long as
/// the cross's arms reach.
///
/// @param canvas where it is drawn
/// @param rect the button, in points
/// @param glyph what it shows
/// @param hovered the pointer is over it
void draw_collapse_button(const Canvas& canvas, const Rect& rect, TitleGlyph glyph, bool hovered) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    const int32_t radius = control_radius_for(rect.height);
    if (hovered)
        blend_corner_rect(canvas, rect, radius, colour::hover, kSolid);
    outline_corner_rect(
        canvas, rect, radius, hovered ? colour::control_hover : colour::control_border
    );
    const int32_t mark = std::max(rect.width - 2 * kMarkInset, int32_t{0});
    const int32_t arm = std::max((mark / 2) | 1, int32_t{1});
    const int32_t left = rect.x + (rect.width - arm) / 2;
    const int32_t top = rect.y + (rect.height - arm) / 2;
    const int32_t middle = arm / 2;
    lay(canvas, {left, top + middle, arm, 1}, colour::text);
    if (glyph == TitleGlyph::plus)
        lay(canvas, {left + middle, top, 1, arm}, colour::text);
}

/// Draws the resize grip: three short diagonals of dots in its corner, in
/// the hint colour, the text colour under the pointer.
///
/// @param canvas where it is drawn
/// @param rect the grip's room, in points
/// @param hovered the pointer is over it
void draw_resize_grip(const Canvas& canvas, const Rect& rect, bool hovered) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    const Colour ink = hovered ? colour::text : colour::hint;
    const int32_t right = right_of(rect) - 2;
    const int32_t bottom = bottom_of(rect) - 2;
    for (int32_t row = 0; row < 3; ++row)
        for (int32_t column = 0; column <= row; ++column)
            lay(canvas, {right - column * 2, bottom - (row - column) * 2, 1, 1}, ink);
}

/// Returns a text's width in a font as the canvas draws it, with tracking
/// after each character but the last.
///
/// @param canvas the canvas
/// @param role the font
/// @param text the text
/// @param tracking extra points a character
/// @return the width, in points
int32_t tracked(const Canvas& canvas, FontRole role, std::string_view text, int32_t tracking) {
    // A tracked line is measured as it is drawn: in the modern look, in
    // the tracked type.
    if (tracking != 0 && canvas.fonts != nullptr)
        return std::max(
            tracked_width(*canvas.fonts, role, text, tracking), measure_text(canvas, role, text)
        );
    const int32_t width = measure_text(canvas, role, text);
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
    int32_t right = right_of(frame) - mini_title_inset;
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
    right = std::max(right, frame.x);
    int32_t left = frame.x + mini_title_inset;
    if (spec.movable) {
        // The handle stands at the title inset, where a dialog's header has
        // its mark; a press anywhere from the edge to the handle takes it.
        parts.grip = {frame.x + 1, frame.y, mini_title_inset - 1 + grip_width, bar};
        left = right_of(parts.grip) + mini_mark_gap;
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
        const Colour shade = colour::edge_dark;
        blend_rect(canvas, {frame.x + 2, bottom_of(frame), frame.width, 2}, shade, kShadowOpacity);
        blend_rect(canvas, {right_of(frame), frame.y + 2, 2, frame.height}, shade, kShadowOpacity);
        blend_rect(
            canvas, {frame.x + 3, bottom_of(frame) + 2, frame.width, 1}, shade, kShadowOpacity / 2
        );
        blend_rect(
            canvas, {right_of(frame) + 2, frame.y + 3, 1, frame.height}, shade, kShadowOpacity / 2
        );
    }
    blend_rounded(canvas, frame, mini_radius, colour::panel, mini_face_opacity);

    // The title band: the bars' surface, and the rule under it while the body shows.
    const Rect& bar = parts.title_bar;
    const bool alone = look.collapsed || parts.body.height <= 0;
    blend_rounded(
        canvas, bar, mini_radius, colour::band, kSolid, alone ? Rounded::all : Rounded::top
    );
    if (!alone)
        lay(canvas, {bar.x + 1, bottom_of(bar) - 1, bar.width - 2, 1}, colour::rule);
    if (parts.grip.width > 0) {
        const Rect handle{
            right_of(parts.grip) - grip_width,
            parts.grip.y + (parts.grip.height - grip_height) / 2,
            grip_width,
            std::min(grip_height, parts.grip.height)
        };
        GripLook grip;
        grip.hovered = look.grip_hovered;
        grip.held = look.dragged;
        draw_grip(canvas, handle, grip);
    }

    Rect words = parts.title;
    if (look.swatch && words.width > kSwatchSide) {
        lay(canvas,
            {words.x, words.y + (words.height - kSwatchSide) / 2, kSwatchSide, kSwatchSide},
            *look.swatch);
        words.x += kSwatchSide + mini_mark_gap;
        words.width -= kSwatchSide + mini_mark_gap;
    }
    if (!look.title.empty() && words.width > 0) {
        const int32_t tracking = look.capitals ? mini_title_tracking : 0;
        const std::string shown = mini_fit(
            canvas,
            look.capitals ? mini_capitals(look.title) : look.title,
            words.width,
            tracking,
            FontRole::regular
        );
        box_text(
            clipped(canvas, words),
            FontRole::regular,
            shown,
            words,
            Align::left,
            look.title_ink.value_or(colour::text),
            tracking
        );
    }
    draw_collapse_button(
        canvas,
        parts.collapse,
        look.collapsed ? TitleGlyph::plus : TitleGlyph::minus,
        look.collapse_hovered
    );
    if (parts.close.width > 0) {
        ButtonLook close;
        close.mark = ButtonMark::close;
        close.hovered = look.close_hovered;
        draw_button(canvas, parts.close, close);
    }
    if (parts.foot.height > 0)
        draw_resize_grip(canvas, parts.resize, look.resize_hovered || look.dragged);
    edge_rounded(canvas, frame, mini_radius, look.dragged ? colour::accent : colour::strong_edge);
}

int32_t mini_title_width(const Fonts* fonts, std::string_view title, bool capitals) {
    const std::string shown = capitals ? mini_capitals(title) : std::string(title);
    const int32_t tracking = capitals ? mini_title_tracking : 0;
    const auto characters = static_cast<int32_t>(character_count(shown));
    if (fonts == nullptr)
        return static_cast<int32_t>(shown.size()) * kCharacterGuess +
               (characters > 1 ? tracking * (characters - 1) : 0);
    if (tracking == 0)
        return text_width(*fonts, FontRole::regular, shown);
    return tracked_width(*fonts, FontRole::regular, shown, tracking);
}

void draw_mini_section(const Canvas& canvas, const Rect& header, const MiniSectionLook& look) {
    if (header.width <= 0 || header.height <= 0)
        return;
    if (look.hovered)
        lay(canvas, header, colour::hover);
    lay(canvas, {header.x, header.y, header.width, 1}, colour::rule);
    // The caret at the title inset, as the window's title is: down while
    // the rows show, right while they are hidden.
    const int32_t middle_x = header.x + mini_title_inset + kCaretRoom / 2;
    const int32_t middle_y = header.y + header.height / 2;
    const Colour caret = colour::accent;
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
            right_of(header) - count_width - mini_title_inset, header.y, count_width, header.height
        };
        box_text(
            clipped(canvas, count), FontRole::small, look.count, count, Align::right, colour::hint
        );
    }
    const Rect words{
        header.x + mini_title_inset + kCaretRoom,
        header.y,
        std::max(
            header.width - kCaretRoom - count_width - 2 * mini_title_inset - mini_inset, int32_t{0}
        ),
        header.height
    };
    if (words.width > 0 && !look.title.empty())
        box_text(
            clipped(canvas, words),
            FontRole::small,
            mini_fit(canvas, mini_capitals(look.title), words.width, mini_title_tracking),
            words,
            Align::left,
            look.hovered ? colour::text : colour::quiet,
            mini_title_tracking
        );
}

void draw_mini_section_body(const Canvas& canvas, const Rect& body) {
    lay(canvas, body, colour::list);
}

void draw_mini_button(const Canvas& canvas, const Rect& rect, const MiniButtonLook& look) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    ButtonLook button;
    button.caption = look.text.empty()
                         ? std::string()
                         : mini_fit(canvas, look.text, std::max(rect.width - 2 * mini_inset, 0));
    button.style = look.primary && look.enabled ? ButtonStyle::accent : ButtonStyle::plain;
    button.hovered = look.hovered;
    button.held = look.on;
    button.enabled = look.enabled;
    draw_button(canvas, rect, button);
}

int32_t mini_filter_width(const Fonts* fonts, std::string_view text, bool swatch) {
    const int32_t room = swatch ? mini_filter_swatch_room : 0;
    if (fonts == nullptr)
        return static_cast<int32_t>(text.size()) * kCharacterGuess +
               2 * compact_metrics.chip_padding + room;
    ChipLook chip;
    chip.text = std::string(text);
    chip.state = ChipState::filter;
    return chip_width(*fonts, chip) + room;
}

void draw_mini_filter(const Canvas& canvas, const Rect& rect, const MiniFilterLook& look) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    const int32_t height = std::min(rect.height, compact_metrics.chip_height);
    const Rect chip_rect{rect.x, rect.y + (rect.height - height) / 2, rect.width, height};
    const int32_t room = look.swatch ? mini_filter_swatch_room : 0;
    ChipLook chip;
    chip.text = mini_fit(
        canvas,
        look.text,
        std::max(rect.width - 2 * compact_metrics.chip_padding - room, int32_t{0})
    );
    chip.state = ChipState::filter;
    chip.selected = look.on;
    chip.hovered = look.hovered;
    if (!look.swatch) {
        draw_chip(canvas, chip_rect, chip);
        return;
    }
    // The chip's ground alone, then the swatch and the words in its colour,
    // together in its middle.
    const std::string words = std::move(chip.text);
    chip.text.clear();
    draw_chip(canvas, chip_rect, chip);
    const int32_t words_width = measure_text(canvas, FontRole::small, words);
    const int32_t left = chip_rect.x + (chip_rect.width - room - words_width) / 2;
    lay(canvas,
        {left,
         chip_rect.y + (chip_rect.height - mini_filter_swatch) / 2,
         mini_filter_swatch,
         mini_filter_swatch},
        *look.swatch);
    const Rect box{left + room, chip_rect.y, words_width + 1, chip_rect.height};
    box_text(
        clipped(canvas, chip_rect),
        FontRole::small,
        words,
        box,
        Align::left,
        look.on ? colour::text : colour::text_secondary
    );
}

void draw_mini_field(
    const Canvas& canvas,
    const Rect& rect,
    std::string_view text,
    bool focused,
    bool selected,
    bool hovered
) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    SearchLook field;
    field.field.text = std::string(text);
    // The caret at the end while it takes the keys; otherwise the text's start shows.
    field.field.caret = focused ? field.field.text.size() : 0;
    field.focused = focused && !selected;
    field.hovered = hovered;
    field.magnifier = false;
    draw_search(canvas, rect, field);
    if (focused && selected) {
        // Typing replaces the text: the accent's border, and its tint over the words.
        outline_corner_rect(canvas, rect, control_radius_for(rect.height), colour::accent);
        if (!text.empty()) {
            const int32_t inset = compact_metrics.field_inset;
            const int32_t width =
                std::min(measure_text(canvas, FontRole::regular, text) + 1, rect.width - 2 * inset);
            blend_rect(
                canvas,
                {rect.x + inset, rect.y + 2, width, rect.height - 4},
                colour::accent,
                kSelectedTint
            );
        }
    }
}

Rect mini_switch_track(const Rect& room) noexcept {
    const int32_t height = std::min(mini_switch_height, room.height);
    return {
        room.x, room.y + (room.height - height) / 2, std::min(mini_switch_width, room.width), height
    };
}

void draw_mini_switch(
    const Canvas& canvas, const Rect& room, std::string_view words, bool on, bool hovered
) {
    if (room.width <= 0 || room.height <= 0)
        return;
    const Rect track = mini_switch_track(room);
    SwitchLook look;
    look.on = on;
    look.hovered = hovered;
    draw_switch(canvas, track, look);
    const int32_t words_x = right_of(track) + mini_mark_gap;
    const Rect box{words_x, room.y, std::max(right_of(room) - words_x, int32_t{0}), room.height};
    if (box.width > 0 && !words.empty())
        box_text(
            clipped(canvas, box),
            FontRole::small,
            mini_fit(canvas, words, box.width),
            box,
            Align::left,
            on || hovered ? colour::text : colour::text_secondary
        );
}

void draw_mini_scroll(
    const Canvas& canvas, const Rect& track, std::size_t first, std::size_t shown, std::size_t total
) {
    if (track.width <= 0 || track.height <= 0 || total == 0 || shown >= total)
        return;
    const Rect well{
        right_of(track) - std::min(mini_scroll_width, track.width),
        track.y,
        std::min(mini_scroll_width, track.width),
        track.height
    };
    const int32_t radius = well.width / 2;
    blend_corner_rect(canvas, well, radius, colour::well, kSolid);
    const auto room = static_cast<int64_t>(well.height);
    const int64_t thumb = std::min<int64_t>(
        room,
        std::max<int64_t>(
            compact_metrics.least_thumb_height,
            room * static_cast<int64_t>(shown) / static_cast<int64_t>(total)
        )
    );
    const auto beyond = static_cast<int64_t>(total - shown);
    const int64_t along =
        (room - thumb) * static_cast<int64_t>(std::min<std::size_t>(first, total - shown)) / beyond;
    blend_corner_rect(
        canvas,
        {well.x, well.y + static_cast<int32_t>(along), well.width, static_cast<int32_t>(thumb)},
        radius,
        colour::control_hover,
        kSolid
    );
}

std::string mini_capitals(std::string_view text) {
    std::string capitals(text);
    for (char& letter : capitals)
        if (letter >= 'a' && letter <= 'z')
            letter = static_cast<char>(letter - 'a' + 'A');
    return capitals;
}

std::string mini_fit(
    const Canvas& canvas, std::string_view text, int32_t width, int32_t tracking, FontRole role
) {
    if (tracked(canvas, role, text, tracking) <= width)
        return std::string(text);
    return fit(text, width, [&canvas, role, tracking](std::string_view part) {
        return tracked(canvas, role, part, tracking);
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
    const int32_t padding = compact_metrics.hover_card_padding;
    return {
        widest + 2 * padding + 1, static_cast<int32_t>(lines.size()) * row_height + 2 * padding
    };
}

void draw_mini_tip(
    const Canvas& canvas, const Rect& rect, std::span<const std::string> lines, int32_t row_height
) {
    if (rect.width <= 0 || rect.height <= 0 || lines.empty())
        return;
    blend_rect(
        canvas, {rect.x + 1, bottom_of(rect), rect.width, 1}, colour::edge_dark, kShadowOpacity
    );
    blend_rounded(canvas, rect, mini_radius, colour::band, kSolid);
    edge_rounded(canvas, rect, mini_radius, colour::strong_edge);
    const int32_t padding = compact_metrics.hover_card_padding;
    int32_t row = rect.y + padding;
    const Canvas inside = clipped(canvas, rect);
    for (const std::string& line : lines) {
        box_text(
            inside,
            FontRole::small,
            line,
            {rect.x + padding, row, rect.width - 2 * padding, row_height},
            Align::left,
            colour::text
        );
        row += row_height;
    }
}

} // namespace oa::ui::kit
