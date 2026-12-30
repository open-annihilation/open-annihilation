// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text the installed fonts cannot draw, in the fonts that travel with the game
// and the faces of a language pack. The installed fonts hold the 8-bit code page
// Windows-1252. A text with any other character is UTF-8 and is drawn here, and
// so is every word while the language shown is drawn in the modern fonts. A line
// is laid out whole, so letters that join and stack do.
#pragma once

#include "oa/platform/text_font.hpp"
#include "oa/present/drawing/caption_layout.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::text::modern {

/// How the language shown is written.
struct Language {
    bool whole{};                   ///< every text with a letter is drawn in the modern fonts
    int32_t least_ideograph_size{}; ///< least pixels per em of an ideograph; 0 for none
};

/// A caption drawn in a box, and what became of it there.
struct BoxedCaption {
    std::string_view text{};
    int32_t box_width{};
    int32_t box_height{};
    int32_t width{};        ///< the pixels its widest line takes at the size asked for
    int32_t nominal_size{}; ///< the pixels per em asked for
    int32_t size{};         ///< those it is drawn at
    int32_t rows{};         ///< the rows it is drawn in
    bool cut{};             ///< it ends in an ellipsis
};

/// The fonts and the painting of the program that draws the texts.
///
/// `fonts` returns the open stack, or null when this copy of the game has none:
/// the installed fonts then draw every text, with a question mark for a character
/// they lack. `paint` puts a drawn line into the picture: `slot` is the installed
/// font it stands in for, whose colour it takes, `x` the pen's column and
/// `baseline` the row its letters stand on.
struct Hooks {
    void* context{};
    oa::platform::text_font::FontStack* (*fonts)(void* context){};
    void (*paint)(
        void* context,
        int32_t slot,
        int32_t x,
        int32_t baseline,
        const oa::platform::text_font::Coverage& line
    ){};
    /// How the language shown is written; null for one the installed fonts draw.
    const Language* language{};
    /// Is told of every caption drawn in a box, for a report of the texts; null for none.
    void (*boxed)(const BoxedCaption& caption){};
    /// The modern fonts draw every text, while the parts of one line are measured and
    /// drawn one by one.
    bool whole_line{};
};

/// Which layer of a styled line `draw` is handing to `Hooks::paint`.
enum class DrawnInk : uint8_t {
    letters, ///< the letters themselves
    shade,   ///< the shadow, or the box behind the line
    edge,    ///< the outline round the letters
};

/// The layer the draw in progress is painting.
///
/// @return letters, except while a styled line paints its box, outline or shadow
[[nodiscard]] DrawnInk drawn_ink() noexcept;

/// Whether the installed text settings ask for the modern letters.
///
/// On asks for them at whatever size, outline, shadow and background are set.
/// Off asks for the installed letters. No installed settings asks for none.
/// A language pack that draws every letter in the modern fonts does so on its
/// own, with the switch off.
///
/// @return true when installed text settings have modern fonts on
[[nodiscard]] bool modern_letters_asked() noexcept;

/// The installed font a line stands in for.
struct Font {
    int32_t slot{};        ///< its slot
    int32_t line_height{}; ///< the height of its capital I
    int32_t spacing{};     ///< the step between two rows of a wrapped text
    bool bold{};           ///< it is one of the bold fonts
};

/// Makes a text ready for the fonts that draw it.
///
/// Installed text is in the code page. A language pack's text and what players
/// type are UTF-8. A text the installed fonts draw comes back in the code page; for
/// the modern fonts it comes back in UTF-8, with a byte of no UTF-8 character read
/// in the code page. Such a byte after a character of UTF-8 is what a buffer kept
/// of the next one, and is dropped.
///
/// @param hooks the modern fonts, or null for none, which leaves the text as it is
/// @param[in,out] text the text
/// @return true when the modern fonts draw it
[[nodiscard]] bool prepare(const Hooks* hooks, std::string& text);

/// Lists where the characters that `prepare` keeps of a text start.
///
/// @param text the text as it was given to `prepare`
/// @return the places, one for each character of the prepared text, in order
[[nodiscard]] std::vector<std::size_t> character_starts(std::string_view text);

/// Lists a line's characters with the pen after each.
///
/// @param hooks the modern fonts
/// @param font the font the line stands in for
/// @param line one line of UTF-8
/// @return the characters, in order
[[nodiscard]] std::vector<oa::present::drawing::GlyphEnd>
characters(const Hooks& hooks, const Font& font, std::string_view line);

/// Measures one line.
///
/// @param hooks the modern fonts
/// @param font the font the line stands in for
/// @param line one line of UTF-8
/// @return its width in pixels
[[nodiscard]] int32_t width(const Hooks& hooks, const Font& font, std::string_view line);

/// Breaks a text into rows, at the places its script allows.
///
/// @param hooks the modern fonts
/// @param font the font the text stands in for
/// @param room the row's width in pixels; a row stays below it
/// @param text UTF-8, with line feeds where it already breaks
/// @return where each row lies in the text
[[nodiscard]] std::vector<oa::present::drawing::CaptionRow>
rows(const Hooks& hooks, const Font& font, int32_t room, std::string_view text);

/// Gives the step between two rows, which leaves room for marks over and under letters.
///
/// @param font the font the text stands in for
/// @return the step in pixels, the installed font's own or more
[[nodiscard]] int32_t row_spacing(const Font& font) noexcept;

/// Draws one line from the pen, with its letters standing where the installed font's do.
///
/// @param hooks the modern fonts
/// @param font the font the line stands in for
/// @param x the pen's column
/// @param y the top of the installed font's line
/// @param line one line of UTF-8
void draw(const Hooks& hooks, const Font& font, int32_t x, int32_t y, std::string_view line);

/// Draws a caption whole inside a box.
///
/// A caption that is too large for its box is drawn smaller. One that is still
/// too wide at the smallest size that can be read takes more rows where the
/// box has room, and otherwise ends in an ellipsis.
///
/// @param hooks the modern fonts
/// @param font the font the caption stands in for
/// @param x left edge in pixels
/// @param y top edge in pixels
/// @param box_width width in pixels
/// @param box_height height in pixels
/// @param text the caption, UTF-8
/// @param style where it lies in the box, and whether it wraps
/// @param close_rows its rows may stand as close as their letters are high, when a low box
///     holds the caption no other way
void draw_box(
    const Hooks& hooks,
    const Font& font,
    int32_t x,
    int32_t y,
    int32_t box_width,
    int32_t box_height,
    std::string_view text,
    const oa::present::drawing::CaptionBoxStyle& style,
    bool close_rows = false
);

} // namespace oa::kingdoms::ui::text::modern
