// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Provisional: this header changes whenever OA's screens need it to, until the kit is declared stable (src/ui/kit/README.md).

// Mini windows: the small tool panels a screen lays over a picture, such as
// Brain Lab's seat bar, console and unit inspector, drawn as OA's own
// windows are, at a tool's size. Each is the dialog's face over the picture,
// its corners rounded as a control's, with a title band in the bars' colour
// and the hairline rule under it, the title in tracked capitals in the
// window title's type at the dialogs' title inset, a drag handle to move a
// floating window, a collapse button (a minus, a plus while collapsed) and a
// close mark (the kit's cross); a collapsed window is its title band alone.
// In its body, collapsible sections (the section heading's tracked capitals
// with an accent caret and a count), the kit's buttons, filter chips,
// switch and text field at a tool's size, a scroll bar and a hover tip in
// the hover card's colours. Every colour is a token of oa/ui/kit/theme.hpp
// and every text is drawn in the kit's fonts (FontRole), so the classic and
// the modern looks both apply. The parts are laid out in points; the screen
// names its own controls.
#pragma once

#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::kit {

/// How opaque a mini window's face is over the picture under it, in 256ths:
/// the dialog's face, with a little of the picture showing through.
inline constexpr uint32_t mini_face_opacity = 240;
/// A mini window's title band's height, in points: a text field's height
/// and a hairline above and below it, so the band holds the kit's controls.
inline constexpr int32_t mini_title_height =
    compact_metrics.field_height + 2 * compact_metrics.hairline;
/// A control's height in a title band or a strip, in points: a text field's.
inline constexpr int32_t mini_control_height = compact_metrics.field_height;
/// The title's inset from a window's left edge, and the title band's
/// buttons' from its right edge, in points: the dialogs' header padding.
inline constexpr int32_t mini_title_inset = compact_metrics.padding;
/// A title band button's side, in points: a state icon's square.
inline constexpr int32_t mini_button_side = compact_metrics.state_icon_side;
/// Points between the title band's buttons, and between chips: the chips' gap.
inline constexpr int32_t mini_button_gap = compact_metrics.chip_gap;
/// Points between a mark and its words: the drag handle or a swatch and the
/// title, a switch and its caption. The header's gap after its mark.
inline constexpr int32_t mini_mark_gap = compact_metrics.header_gap;
/// Points between a window's edge and what it holds: the room the screens
/// keep round a control.
inline constexpr int32_t mini_inset = compact_metrics.focus_inset;
/// The corners' radius, in points: a control's radius for the title band's height.
inline constexpr int32_t mini_radius = control_radius_for(mini_title_height);
/// A section header's height, in points: a line of small text.
inline constexpr int32_t mini_section_height = compact_metrics.small_line;
/// The height of the strip along a resizable window's bottom that holds its
/// resize grip, in points.
inline constexpr int32_t mini_foot_height = 7;
/// Extra points after each character of a title in capitals: the section
/// heading's tracking.
inline constexpr int32_t mini_title_tracking = compact_metrics.heading_tracking;
/// The scroll bar's width, in points: the kit's scroll thumb's.
inline constexpr int32_t mini_scroll_width = compact_metrics.scroll_thumb_width;
/// A hover tip's widest line, in points.
inline constexpr int32_t mini_tip_most_width = 260;
/// A hover tip's most lines.
inline constexpr std::size_t mini_tip_most_lines = 12;
/// Points between the pointer and a hover tip.
inline constexpr int32_t mini_tip_offset = 10;
/// A switch's track in a strip, in points: a line of small text high and
/// as wide as the kit's switch is for its height.
inline constexpr int32_t mini_switch_height = compact_metrics.small_line;
/// The switch's track's width, in points.
inline constexpr int32_t mini_switch_width =
    mini_switch_height * compact_metrics.switch_track_width / compact_metrics.switch_height;

/// What a mini window has.
struct MiniWindowSpec {
    bool collapsible{true}; ///< a collapse button, before the close mark
    bool closable{};        ///< a close mark, at the title band's right
    bool movable{};         ///< a drag handle before the title: the window floats
    bool resizable{};       ///< a foot along its bottom with a resize grip at the right
};

/// Where a mini window's parts lie, in points. A part the window does not
/// have is empty.
struct MiniWindowParts {
    Rect frame{};     ///< the whole window: its title band alone while collapsed
    Rect title_bar{}; ///< the title band across the top
    Rect grip{};      ///< the drag handle at the title band's left, the room a press takes
    Rect title{};     ///< the title's room, from the title inset (after the handle) to the buttons
    Rect collapse{};  ///< the collapse button
    Rect close{};     ///< the close mark
    Rect body{};      ///< inside the edge, under the title band; empty while collapsed
    Rect foot{};      ///< the strip under the body that holds the resize grip
    Rect resize{};    ///< the resize grip at the foot's right
};

/// Lays a mini window's parts out in a frame. The title band takes
/// mini_title_height points across the top; mini_title_inset points in from
/// its right the close mark and then the collapse button, each
/// mini_button_side points square, mini_button_gap points apart and centred
/// on the band's height; the title mini_title_inset points in from the left,
/// after the drag handle and mini_mark_gap points where the window moves (the
/// handle stands where a dialog's header has its mark, and a press anywhere
/// in the inset and on the handle takes it). The body takes the rest inside
/// the one-point edge, less the foot of a resizable window.
///
/// @param frame the window, in points; a collapsed one need only be as high
///     as its title band
/// @param spec what the window has
/// @param collapsed the window shows its title band alone
/// @return the parts; the frame's height is the title band's while collapsed
[[nodiscard]] MiniWindowParts
mini_window_parts(const Rect& frame, const MiniWindowSpec& spec, bool collapsed) noexcept;

/// How a mini window is drawn.
struct MiniWindowLook {
    std::string title{}; ///< the title, already looked up
    /// The title is drawn in capitals, tracked, as a dialog's title is; off,
    /// as it is and untracked (a unit's name, a file's path).
    bool capitals{true};
    /// A swatch before the title, such as a seat's colour; none draws none.
    std::optional<Colour> swatch{};
    /// The title's colour; none takes the text colour.
    std::optional<Colour> title_ink{};
    bool collapsed{};    ///< the window shows its title band alone
    bool floating{};     ///< the window casts a shadow
    bool grip_hovered{}; ///< the pointer is over the handle, or the title band of a moving window
    bool collapse_hovered{}; ///< the pointer is over the collapse button
    bool close_hovered{};    ///< the pointer is over the close mark
    bool resize_hovered{};   ///< the pointer is over the resize grip
    bool dragged{};          ///< the window is being moved or resized: its edge takes the accent
};

/// Draws a mini window: a floating window's shadow, the face, the title band
/// and its rule, the drag handle (the kit's grip), the swatch, the title
/// (shortened with an ellipsis to its room), the collapse button and the
/// close mark, the foot's resize grip, and the strong edge, its corners
/// rounded by mini_radius. The body is left as the face: the screen draws in
/// it. Every part is drawn with blends.
///
/// @param canvas where it is drawn
/// @param parts where its parts lie
/// @param look its words and state
void draw_mini_window(
    const Canvas& canvas, const MiniWindowParts& parts, const MiniWindowLook& look
);

/// Returns how wide a mini window's title is drawn: in the regular font,
/// in capitals and tracked, or as it is.
///
/// @param fonts the fonts; null guesses six points a byte
/// @param title the title
/// @param capitals the title is drawn in capitals
/// @return the width, in points
[[nodiscard]] int32_t mini_title_width(const Fonts* fonts, std::string_view title, bool capitals);

/// How a section header is drawn.
struct MiniSectionLook {
    std::string title{}; ///< the section's name, already looked up
    std::string count{}; ///< digits at its right, such as "14"; empty draws none
    bool collapsed{};    ///< the section's rows are hidden: the caret points right
    bool hovered{};      ///< the pointer is over the header
};

/// Draws a section header as the kit's section heading: a hairline rule
/// along its top, the accent caret (down while open, right while
/// collapsed) at mini_title_inset from its left, the title in the small
/// font's tracked capitals in the quiet colour (the text colour under the
/// pointer, on the hover surface) and the count in the hint colour,
/// mini_title_inset from its right.
///
/// @param canvas where it is drawn
/// @param header the header, in points; mini_section_height high
/// @param look its words and state
void draw_mini_section(const Canvas& canvas, const Rect& header, const MiniSectionLook& look);

/// Draws a section's body: the list surface under its rows.
///
/// @param canvas where it is drawn
/// @param body the body, in points
void draw_mini_section_body(const Canvas& canvas, const Rect& body);

/// How a small button is drawn.
struct MiniButtonLook {
    std::string text{}; ///< its words, already looked up
    bool hovered{};     ///< the pointer is over it
    /// The panel it opens is open, or the state it starts is on: the
    /// button is drawn pressed in.
    bool on{};
    bool enabled{true}; ///< off, it is the kit's disabled button: nothing to do yet
    bool primary{};     ///< the action the screen offers now: the accent's face
};

/// Draws a small button as the kit draws a button (draw_button): the
/// secondary raised face and border, the accent's face for a primary one,
/// the hover surface pressed in while on, and the disabled look; its words in
/// the small font, centred and shortened with an ellipsis to fit.
///
/// @param canvas where it is drawn
/// @param rect the button, in points
/// @param look its words and state
void draw_mini_button(const Canvas& canvas, const Rect& rect, const MiniButtonLook& look);

/// How a filter chip is drawn.
struct MiniFilterLook {
    std::string text{}; ///< its words, already looked up
    bool hovered{};     ///< the pointer is over it
    bool on{};          ///< the filter is on
    /// A swatch in this colour before its words, such as a seat's; none draws none.
    std::optional<Colour> swatch{};
};

/// A filter chip's swatch's side, in points, and the room it takes before
/// the words with its gap.
inline constexpr int32_t mini_filter_swatch = 6;
inline constexpr int32_t mini_filter_swatch_room = mini_filter_swatch + mini_inset * 2;

/// Returns a filter chip's width for its words: the kit's chip_width, and
/// a swatch's room where it has one.
///
/// @param fonts the fonts; null guesses six points a byte
/// @param text the words
/// @param swatch the chip has a swatch before its words
/// @return the width, in points
[[nodiscard]] int32_t
mini_filter_width(const Fonts* fonts, std::string_view text, bool swatch = false);

/// Draws a filter chip as the kit draws a filter (draw_chip): the label's
/// flat tint inside its border, or the selected surface with the accent's
/// edge while it is on, chip_height high and centred in the rectangle's
/// height; a swatch, where it has one, before its words, both in the
/// chip's middle.
///
/// @param canvas where it is drawn
/// @param rect the chip's room, in points
/// @param look its words and state
void draw_mini_filter(const Canvas& canvas, const Rect& rect, const MiniFilterLook& look);

/// Draws a text field as the kit draws its text field (draw_search, with no
/// magnifier): the well with the control border, the accent border and the
/// soft ring while it takes the keys, the text in the regular font and the
/// caret at its end. A selected text is drawn under the accent's tint, so
/// typing replaces it.
///
/// @param canvas where it is drawn
/// @param rect the field, in points
/// @param text its text
/// @param focused it takes the keys
/// @param selected its whole text is selected
/// @param hovered the pointer is over it
void draw_mini_field(
    const Canvas& canvas,
    const Rect& rect,
    std::string_view text,
    bool focused,
    bool selected,
    bool hovered = false
);

/// Returns a switch's track in a control's room: mini_switch_width by
/// mini_switch_height points, at its left and centred on its height.
///
/// @param room the control's room, in points
/// @return the track
[[nodiscard]] Rect mini_switch_track(const Rect& room) noexcept;

/// Draws a switch with its words after it, as Settings draws an Off/On row
/// (draw_switch): the accent's track and the dark knob at its right while
/// on, the selected surface and the light knob at its left while off; the
/// words in the small font, the text colour while on and the secondary
/// text's while off.
///
/// @param canvas where it is drawn
/// @param room the switch and its words, in points
/// @param words its words, already looked up
/// @param on it is on
/// @param hovered the pointer is over it
void draw_mini_switch(
    const Canvas& canvas, const Rect& room, std::string_view words, bool on, bool hovered
);

/// Draws a scroll bar along the right of a scrolled list, as the kit draws
/// one (draw_scroll_bar): the well, and the thumb where the rows shown lie
/// among all of them, at least least_thumb_height points or the track.
/// Nothing is drawn while every row shows.
///
/// @param canvas where it is drawn
/// @param track the list's room, in points; the bar lies at its right edge
/// @param first the first row shown
/// @param shown the rows shown
/// @param total every row
void draw_mini_scroll(
    const Canvas& canvas, const Rect& track, std::size_t first, std::size_t shown, std::size_t total
);

/// Returns a text in capitals: each ASCII letter made a capital, every other
/// character kept, as a dialog's heading is.
///
/// @param text the text, in UTF-8
/// @return the text in capitals
[[nodiscard]] std::string mini_capitals(std::string_view text);

/// Returns a text shortened to a width with an ellipsis, measured in a font
/// as the canvas draws it (fit).
///
/// @param canvas the canvas
/// @param text the text
/// @param width the room, in points
/// @param tracking extra points after each character but the last
/// @param role the font
/// @return the text as it fits
[[nodiscard]] std::string mini_fit(
    const Canvas& canvas,
    std::string_view text,
    int32_t width,
    int32_t tracking = 0,
    FontRole role = FontRole::small
);

/// Returns the lines of a hover tip: a text wrapped to mini_tip_most_width
/// points in the small font, at most mini_tip_most_lines lines, the last
/// ending with an ellipsis when more were made.
///
/// @param measure a text's width in the small font
/// @param text the text, in UTF-8; a new line starts a line
/// @return the lines; none for an empty text
[[nodiscard]] std::vector<std::string>
mini_tip_lines(const Measure& measure, std::string_view text);

/// Returns where a hover tip shows: below and to the right of the pointer by
/// mini_tip_offset points, moved to its other side where it would cross the
/// room's right or bottom edge, and kept in the room.
///
/// @param room where the tip may lie, in points
/// @param at the pointer, in points
/// @param size the tip's width and height, in points
/// @return the tip's rectangle
[[nodiscard]] Rect mini_tip_rect(const Rect& room, Point at, Point size) noexcept;

/// Returns a hover tip's size for its lines: the widest line and a row for
/// each, with the hover card's padding round them.
///
/// @param measure a text's width in the small font
/// @param lines the lines
/// @param row_height points from one line to the next
/// @return the width and height, in points
[[nodiscard]] Point
mini_tip_size(const Measure& measure, std::span<const std::string> lines, int32_t row_height);

/// Draws a hover tip in the hover card's colours: the bars' surface inside
/// the strong edge, its corners rounded, and its lines in the text colour,
/// a row each.
///
/// @param canvas where it is drawn
/// @param rect the tip, in points (mini_tip_rect)
/// @param lines its lines
/// @param row_height points from one line to the next
void draw_mini_tip(
    const Canvas& canvas, const Rect& rect, std::span<const std::string> lines, int32_t row_height
);

} // namespace oa::ui::kit
