// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Provisional: this header changes whenever OA's screens need it to, until the kit is declared stable (src/ui/kit/README.md).

// Mini windows: the small tool panels a screen lays over a picture, such as
// Brain Lab's seat bar, console and unit inspector. Each is a translucent
// dark face with a one-point edge and slightly rounded corners, a title bar
// of quiet capitals with a grip to move it, a collapse button (a minus, a
// plus while collapsed) and a close button (a cross), and a body; a
// collapsed window is its title bar alone, a thin strip. In its body,
// collapsible sections (a tinted header strip with a caret, its title and a
// count, over a darker well), small buttons and filters, a field, a thin
// scroll thumb and a hover tip that shows a text the body had to shorten.
// The look follows a developer's tool rather than the game's dialogs: cool
// grey-blue surfaces, quiet capitals and a violet accent (mini_colour). The
// parts are laid out in points; the screen names its own controls.
#pragma once

#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::kit {

/// A mini window's colours: their own values, a cool grey-blue ramp from the
/// well under a section's rows to the hover surface, two text tones and a
/// violet accent.
namespace mini_colour {

/// The window's face, laid over the picture at face_opacity.
inline constexpr Colour face{0x14, 0x18, 0x20};
/// How opaque the face is, in 256ths: the picture shows a little through it.
inline constexpr uint32_t face_opacity = 236;
/// The darkest surface: a section's body, a field, the console's lines.
inline constexpr Colour well{0x0f, 0x11, 0x15};
/// A button's face.
inline constexpr Colour raised{0x16, 0x1a, 0x21};
/// A section's header strip, and the title bar.
inline constexpr Colour strip{0x1d, 0x22, 0x2b};
/// A button, a header or a row under the pointer.
inline constexpr Colour hover{0x25, 0x2b, 0x36};
/// Edges, outlines and rules.
inline constexpr Colour edge{0x2a, 0x31, 0x3d};
/// Text.
inline constexpr Colour text{0xd7, 0xde, 0xe8};
/// Quiet text: titles, labels and headings.
inline constexpr Colour muted{0x8a, 0x93, 0xa3};
/// The accent: a caret, a filter that is on, a focused field, a value
/// that leads.
inline constexpr Colour accent{0x8b, 0x5c, 0xf6};
/// The accent's light tone, for text over a dark ground.
inline constexpr Colour accent_light{0xa7, 0x84, 0xff};
/// Something that went wrong: a stop, a mistake.
inline constexpr Colour danger{0xf8, 0x51, 0x49};
/// Something that went well.
inline constexpr Colour good{0x3f, 0xb9, 0x50};
/// A filter that is on: the accent laid over the strip at a fifth.
inline constexpr Colour accent_tint = mixed(accent, strip, 51);
/// A filter's edge while it is on: the accent over the face at three tenths.
inline constexpr Colour accent_edge = mixed(accent, face, 77);
/// The shadow a floating window casts.
inline constexpr Colour shadow{0x00, 0x00, 0x00};
/// How dark the shadow's inner band is, in 256ths; the outer band is half.
inline constexpr uint32_t shadow_opacity = 96;

} // namespace mini_colour

/// A mini window's title bar's height, in points.
inline constexpr int32_t mini_title_height = 12;
/// A title bar button's side, in points: the collapse and close buttons.
inline constexpr int32_t mini_button_side = 9;
/// Points between the title bar's buttons, and between them and its right edge.
inline constexpr int32_t mini_button_gap = 2;
/// The grip's width at the title bar's left, in points.
inline constexpr int32_t mini_grip_width = 7;
/// Points between a window's edge and what it holds.
inline constexpr int32_t mini_inset = 2;
/// The corners' radius, in points.
inline constexpr int32_t mini_radius = 2;
/// A section header's height, in points.
inline constexpr int32_t mini_section_height = 11;
/// The height of the strip along a resizable window's bottom that holds its
/// resize grip, in points.
inline constexpr int32_t mini_foot_height = 7;
/// Extra points after each character of a title in capitals.
inline constexpr int32_t mini_title_tracking = 1;
/// The scroll thumb's width, in points.
inline constexpr int32_t mini_scroll_width = 2;
/// A hover tip's widest line, in points.
inline constexpr int32_t mini_tip_most_width = 260;
/// A hover tip's most lines.
inline constexpr std::size_t mini_tip_most_lines = 12;
/// Points between the pointer and a hover tip.
inline constexpr int32_t mini_tip_offset = 10;

/// What a mini window has.
struct MiniWindowSpec {
    bool collapsible{true}; ///< a collapse button, before the close button
    bool closable{};        ///< a close button, at the title bar's right
    bool movable{};         ///< a grip at the title bar's left: the window floats
    bool resizable{};       ///< a foot along its bottom with a resize grip at the right
};

/// Where a mini window's parts lie, in points. A part the window does not
/// have is empty.
struct MiniWindowParts {
    Rect frame{};     ///< the whole window: its title bar alone while collapsed
    Rect title_bar{}; ///< the title bar across the top
    Rect grip{};      ///< the grip at the title bar's left
    Rect title{};     ///< the title's room, between the grip and the buttons
    Rect collapse{};  ///< the collapse button
    Rect close{};     ///< the close button
    Rect body{};      ///< inside the edge, under the title bar; empty while collapsed
    Rect foot{};      ///< the strip under the body that holds the resize grip
    Rect resize{};    ///< the resize grip at the foot's right
};

/// Lays a mini window's parts out in a frame. The title bar takes
/// mini_title_height points across the top; from its right, inset
/// mini_button_gap points, the close button and then the collapse button,
/// each mini_button_side points square and centred on the title bar's
/// height; the grip mini_grip_width points at its left. The body takes the
/// rest inside the one-point edge, less the foot of a resizable window.
///
/// @param frame the window, in points; a collapsed one need only be as high
///     as its title bar
/// @param spec what the window has
/// @param collapsed the window shows its title bar alone
/// @return the parts; the frame's height is the title bar's while collapsed
[[nodiscard]] MiniWindowParts
mini_window_parts(const Rect& frame, const MiniWindowSpec& spec, bool collapsed) noexcept;

/// How a mini window is drawn.
struct MiniWindowLook {
    std::string title{}; ///< the title, already looked up
    /// The title is drawn in capitals, tracked, in the quiet colour; off, as
    /// it is, in the text colour (a unit's name, a file's path).
    bool capitals{true};
    /// A swatch before the title, such as a seat's colour; none draws none.
    std::optional<Colour> swatch{};
    /// The title's colour; none takes the quiet colour for capitals and the
    /// text colour otherwise.
    std::optional<Colour> title_ink{};
    bool collapsed{};        ///< the window shows its title bar alone
    bool floating{};         ///< the window casts a shadow
    bool grip_hovered{};     ///< the pointer is over the grip, or the title bar of a moving window
    bool collapse_hovered{}; ///< the pointer is over the collapse button
    bool close_hovered{};    ///< the pointer is over the close button
    bool resize_hovered{};   ///< the pointer is over the resize grip
    bool dragged{};          ///< the window is being moved or resized
};

/// Draws a mini window: a floating window's shadow, the face, the title bar
/// strip and the rule under it, the grip's dots, the swatch, the title
/// (shortened with an ellipsis to its room), the buttons, the foot's resize
/// grip, and the edge, its corners rounded by mini_radius. The body is left
/// as the face: the screen draws in it.
///
/// @param canvas where it is drawn
/// @param parts where its parts lie
/// @param look its words and state
void draw_mini_window(
    const Canvas& canvas, const MiniWindowParts& parts, const MiniWindowLook& look
);

/// How a section header is drawn.
struct MiniSectionLook {
    std::string title{}; ///< the section's name, already looked up
    std::string count{}; ///< digits at its right, such as "14"; empty draws none
    bool collapsed{};    ///< the section's rows are hidden: the caret points right
    bool hovered{};      ///< the pointer is over the header
};

/// Draws a section header: the strip, its edge, the accent caret (down while
/// open, right while collapsed), the title in tracked capitals and the
/// count at the right.
///
/// @param canvas where it is drawn
/// @param header the header, in points; mini_section_height high
/// @param look its words and state
void draw_mini_section(const Canvas& canvas, const Rect& header, const MiniSectionLook& look);

/// Draws a section's body: the well under its rows, edged on three sides.
///
/// @param canvas where it is drawn
/// @param body the body, in points
void draw_mini_section_body(const Canvas& canvas, const Rect& body);

/// How a small button or a filter is drawn.
struct MiniButtonLook {
    std::string text{}; ///< its words, already looked up
    bool hovered{};     ///< the pointer is over it
    bool on{};          ///< a filter that is on, or a button whose panel is open
    bool enabled{true}; ///< off, it is drawn quiet: nothing to do yet
    /// A line in this colour along its bottom, such as a seat's; none draws none.
    std::optional<Colour> underline{};
};

/// Draws a small button or a filter: its face (the accent's tint while it is
/// on), its edge (the accent's while on) and its words centred, shortened
/// with an ellipsis to fit.
///
/// @param canvas where it is drawn
/// @param rect the button, in points
/// @param look its words and state
void draw_mini_button(const Canvas& canvas, const Rect& rect, const MiniButtonLook& look);

/// Draws a field: its well, its edge (the accent's while focused), its text
/// and, while it takes the keys, the caret after it. A selected text is
/// drawn on the accent's tint, so typing replaces it.
///
/// @param canvas where it is drawn
/// @param rect the field, in points
/// @param text its text
/// @param focused it takes the keys
/// @param selected its whole text is selected
void draw_mini_field(
    const Canvas& canvas, const Rect& rect, std::string_view text, bool focused, bool selected
);

/// Draws a thin scroll thumb along the right of a scrolled list: where the
/// rows shown lie among all of them. Nothing is drawn while every row shows.
///
/// @param canvas where it is drawn
/// @param track the list's room, in points; the thumb lies at its right edge
/// @param first the first row shown
/// @param shown the rows shown
/// @param total every row
void draw_mini_scroll(
    const Canvas& canvas, const Rect& track, std::size_t first, std::size_t shown, std::size_t total
);

/// Returns a text in capitals: each ASCII letter made a capital, every other
/// character kept.
///
/// @param text the text, in UTF-8
/// @return the text in capitals
[[nodiscard]] std::string mini_capitals(std::string_view text);

/// Returns a text shortened to a width with an ellipsis, measured in the
/// small font as the canvas draws it (fit).
///
/// @param canvas the canvas
/// @param text the text
/// @param width the room, in points
/// @param tracking extra points after each character but the last
/// @return the text as it fits
[[nodiscard]] std::string
mini_fit(const Canvas& canvas, std::string_view text, int32_t width, int32_t tracking = 0);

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
/// each, with mini_inset points round them.
///
/// @param measure a text's width in the small font
/// @param lines the lines
/// @param row_height points from one line to the next
/// @return the width and height, in points
[[nodiscard]] Point
mini_tip_size(const Measure& measure, std::span<const std::string> lines, int32_t row_height);

/// Draws a hover tip: a raised face with an edge and its lines in the text
/// colour, a row each.
///
/// @param canvas where it is drawn
/// @param rect the tip, in points (mini_tip_rect)
/// @param lines its lines
/// @param row_height points from one line to the next
void draw_mini_tip(
    const Canvas& canvas, const Rect& rect, std::span<const std::string> lines, int32_t row_height
);

} // namespace oa::ui::kit
