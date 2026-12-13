// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's controls as they rest. Each control shows the picture its
// screen file names for the state it opens in, and a static control its text
// in its font; the main menu's four movie buttons carry no picture and show
// nothing until a movie plays. Everything is drawn over the background into
// the 16-bit frame, and each control gets one line that says what it is and
// what of it is drawn.
#pragma once

#include "oa/formats/fnt.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

/// The text the main menu puts on its Version control when it opens.
inline constexpr std::string_view version_text = "v4.0BB";

/// The control whose caption for `version_state` the main menu replaces
/// with `version_text`.
inline constexpr std::string_view version_control = "Version";

/// The state whose caption the main menu replaces on its Version control.
inline constexpr int32_t version_state = 1;

/// Caption style bits. With none set the text is centred both ways.
namespace caption_style {
/// The line starts at the rectangle's left edge.
inline constexpr int32_t left = 0x1;
/// The line ends at the rectangle's right edge.
inline constexpr int32_t right = 0x2;
/// The first line starts at the rectangle's top edge.
inline constexpr int32_t top = 0x4;
/// The last line ends at the rectangle's bottom edge.
inline constexpr int32_t bottom = 0x8;
/// The text is broken into lines at spaces to fit the rectangle's width.
inline constexpr int32_t wrapped = 0x10;
} // namespace caption_style

/// Compares two names, ignoring ASCII case.
///
/// @param left one name
/// @param right the other
/// @return true when they are the same name
[[nodiscard]] bool same_name(std::string_view left, std::string_view right) noexcept;

/// The picture file that holds the pointer's cursor.
inline constexpr std::string_view cursor_file = "cursors.gaf";

/// The sequence of cursor_file the resting pointer shows.
inline constexpr std::string_view cursor_sequence = "cursornormal";

/// The picture files and fonts a drawing has read, kept so the next drawing
/// reads none of them again.
struct PictureCache {
    /// Makes a cache that has read nothing.
    PictureCache();
    /// Lets go of everything read.
    ~PictureCache();
    PictureCache(const PictureCache&) = delete;
    PictureCache& operator=(const PictureCache&) = delete;

    struct Parts;
    std::unique_ptr<Parts> parts;
};

/// What draw_controls drew, or why it stopped.
struct DrawnControls {
    /// One line per control of the screen's root, in the file's order.
    std::vector<std::string> lines{};
    /// Empty when every control was handled; otherwise why the start ends.
    std::string problem{};
};

/// Draws the root's controls over the frame as they rest, in the file's
/// order, and describes each.
///
/// A control's picture is the frame its screen file names for the state it
/// opens in: a frame of a sequence of a picture file under `anims/`, in the
/// colours `oa::formats::fnt::picture_palette` gives that file, stored as an
/// interface picture (`oa::kingdoms::present::palette::expand_interface`) and
/// copied into the frame with its keyed samples left out, its origin at the
/// control's corner. A static control then draws its caption for that state
/// in its font under `fonts/` (`draw_caption`); the Version control's
/// caption is `version_text`. PlayStory, PlayPlayer, PlayComputer and Credits
/// are the main menu's movie buttons: they carry no picture and draw nothing
/// at rest. A control of a kind this start does not draw, and a control
/// inside a control, is described as not drawn.
///
/// @param store the installation's files
/// @param root the screen's first control, whose children are drawn
/// @param[in,out] frame the frame the background is already in
/// @return a line per control, or the reason a picture or font could not be
///     drawn
[[nodiscard]] DrawnControls draw_controls(
    oa::AssetStore& store,
    const oa::formats::gui::Widget& root,
    oa::kingdoms::present::surface::Frame& frame
);

/// Draws the controls as draw_controls does, reading each picture file and
/// font once for every drawing that shares `cache`.
///
/// @param store the installation's files
/// @param root the screen's first control, whose children are drawn
/// @param[in,out] frame the frame the background is already in
/// @param[in,out] cache the files read so far
/// @return a line per control, or the reason a picture or font could not be
///     drawn
[[nodiscard]] DrawnControls draw_controls(
    oa::AssetStore& store,
    const oa::formats::gui::Widget& root,
    oa::kingdoms::present::surface::Frame& frame,
    PictureCache& cache
);

/// Draws the resting pointer's cursor, the first frame of cursor_sequence in
/// `anims/` cursor_file in that file's colours, with its origin at the
/// pointer, leaving out its transparent samples.
///
/// @param store the installation's files
/// @param[in,out] frame the frame drawn into
/// @param x the pointer's column
/// @param y the pointer's row
/// @param[in,out] cache the files read so far
/// @return empty when it was drawn; otherwise why it could not be
[[nodiscard]] std::string draw_cursor(
    oa::AssetStore& store,
    oa::kingdoms::present::surface::Frame& frame,
    int32_t x,
    int32_t y,
    PictureCache& cache
);

/// Breaks a caption into lines no wider than `width`, measured as
/// draw_caption measures them: a character's step and the pair it forms
/// with the next byte add up while they stay below the width; a line feed
/// starts a new line; the character that reaches the width breaks the line
/// at the last space before it, which becomes a line feed, and the count
/// starts again after it.
///
/// @param[in,out] text the caption, its spaces turned into line feeds where
///     it breaks
/// @param width the widest a line may be
/// @param font the font that measures it
/// @return the number of lines; 0 when `width` is below 1, or when a line
///     reaches the width with no space after its start to break at (lines
///     broken before it stay broken)
[[nodiscard]] int32_t
wrap_caption(std::string& text, int32_t width, const oa::formats::fnt::Font& font);

/// Draws a caption in a font inside a rectangle of the frame.
///
/// Each line ends at a line feed or at the end of the text. A character
/// advances the pen by its glyph's width, the size of the glyph's x origin
/// and the font's tracking (numeral tracking for a digit), and then by the
/// kerning pair it forms with the next byte, the end of the text included. A
/// line's width stops growing at the rectangle's width, and the characters
/// counted up to there are drawn. Each line is centred in the width unless
/// `style` puts it at the left or the right edge, and the text is centred in
/// the height unless `style` puts it at the top or the bottom; a line that
/// would start above the rectangle is not drawn, and lines stop once the
/// next would end below it. With `caption_style::wrapped`, the text is first
/// broken into lines no wider than the rectangle at its last space that
/// fits, and more than one line stand one and a half line heights apart; a
/// line with no space to break at draws nothing. Spaces, carriage returns
/// and line feeds are not drawn. At most 767 bytes of the caption are drawn. A glyph is drawn with its origin at the pen, in the font's colours
/// as an interface picture, leaving out pixels of its transparency index.
///
/// @param[in,out] frame the frame drawn into
/// @param font the font, with its colours
/// @param x the rectangle's left edge
/// @param y the rectangle's top edge
/// @param width the rectangle's width
/// @param height the rectangle's height
/// @param text the caption's bytes; a zero byte ends it
/// @param style caption_style bits
/// @return false, drawing nothing, when the font has no colours
[[nodiscard]] bool draw_caption(
    oa::kingdoms::present::surface::Frame& frame,
    const oa::formats::fnt::Font& font,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    std::string_view text,
    int32_t style
);

} // namespace oa::kingdoms::app
