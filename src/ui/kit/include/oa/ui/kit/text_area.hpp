// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Provisional: this header changes whenever OA's screens need it to, until the kit is declared stable (src/ui/kit/README.md).

// The OA UI kit's text area: many lines of the player's own text and a
// caret, for a screen that edits a file. Each line is edited as a text
// field is (input.hpp's insert_text and edit_text), the caret moves across
// the lines, Enter breaks a line and Backspace and Delete join two, and a
// search finds words in the lines. Nothing here draws: a screen shows the
// lines from `top` with each tab as the spaces to the next stop.
#pragma once

#include "oa/ui/kit/input.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::kit {

/// Columns from one tab stop to the next where a text area shows a line,
/// and the spaces Tab types.
inline constexpr std::size_t tab_width = 4;

/// A place in a text area: a line and a byte of it.
struct AreaPlace {
    std::size_t line{};   ///< the line, from 0
    std::size_t column{}; ///< bytes from the line's start, on a character boundary

    /// Tells whether two places are the same.
    ///
    /// @return true when the line and the column are
    bool operator==(const AreaPlace&) const = default;
};

/// Many lines of the player's own text, in UTF-8, and a caret.
struct TextArea {
    /// The lines, without their line breaks. Never empty: an empty text is
    /// one empty line.
    std::vector<std::string> lines{std::string()};
    AreaPlace caret{};  ///< the caret
    std::size_t goal{}; ///< the shown column Up, Down and the page keys keep
    std::size_t top{};  ///< the first line shown
    /// The text read broke its lines with a carriage return and a line
    /// feed, and area_text breaks them so again.
    bool crlf{};
};

/// Makes a text area of a text, with the caret at its start.
///
/// The lines are split at each line feed, and a carriage return before one
/// is dropped; the area then writes both when the text's first line break
/// had both. A text that ends with a line break ends with an empty line.
/// Other characters, tabs among them, are kept as they are.
///
/// @param text the text, in UTF-8
/// @return the area
[[nodiscard]] TextArea text_area(std::string_view text);

/// Returns an area's text: its lines joined by line breaks, a carriage
/// return and a line feed when the area's `crlf` is set and a line feed
/// otherwise.
///
/// @param area the area
/// @return the text
[[nodiscard]] std::string area_text(const TextArea& area);

/// Returns how many characters a line shows before a byte, each tab as the
/// spaces to the next of every tab_width columns.
///
/// @param line the line
/// @param column a byte of it; one past its end counts its whole length
/// @return the shown column
[[nodiscard]] std::size_t shown_column(std::string_view line, std::size_t column) noexcept;

/// Returns the byte of a line a shown column falls on: the character that
/// starts at or covers that column, or the line's end past its last.
///
/// @param line the line
/// @param shown the shown column
/// @return the byte, on a character boundary
[[nodiscard]] std::size_t column_at(std::string_view line, std::size_t shown) noexcept;

/// Returns a line as a text area shows it: each tab as the spaces to the
/// next stop.
///
/// @param line the line
/// @return the shown text
[[nodiscard]] std::string shown_line(std::string_view line);

/// Puts the caret at a place, held to the text: a line past the last is
/// the last, a column past the line's end is its end, and a column inside
/// a character moves back to its start. Up and Down then keep its column.
///
/// @param[in,out] area the area
/// @param at the place
void area_place(TextArea& area, AreaPlace at) noexcept;

/// Inserts typed text at the caret and moves the caret past it, as
/// insert_text does in a field: text that is not well-formed UTF-8, or that
/// holds a control character, is refused whole.
///
/// @param[in,out] area the area
/// @param utf8 the typed text
/// @return true when the text was inserted
bool area_type(TextArea& area, std::string_view utf8);

/// Inserts pasted text at the caret and moves the caret past it. Its line
/// breaks (a line feed, a carriage return, or both) break the line, and
/// each tab is tab_width spaces. Text that is not well-formed UTF-8, or
/// that holds another control character, is refused whole.
///
/// @param[in,out] area the area
/// @param utf8 the pasted text
/// @return true when the text was inserted
bool area_paste(TextArea& area, std::string_view utf8);

/// Breaks the caret's line at the caret, as Enter does. The new line starts
/// with the spaces and tabs the broken line starts with, and the caret goes
/// after them.
///
/// @param[in,out] area the area
void area_break(TextArea& area);

/// Types the spaces from the caret to the next tab stop, as Tab does.
///
/// @param[in,out] area the area
void area_tab(TextArea& area);

/// Applies an editing key to an area.
///
/// Backspace deletes the character before the caret, and at a line's start
/// joins the line to the one above. Delete deletes the character after it,
/// and at a line's end joins the next line to it. Left and Right move one
/// character, across a line break at a line's ends. Up and Down move one
/// line, and Page Up and Page Down `page` lines, keeping the shown column
/// the caret last moved to by another key. Home and End go to the line's
/// start and end. Other keys change nothing.
///
/// @param[in,out] area the area
/// @param pressed the key
/// @param page the lines a page key moves; 0 moves one
/// @return true when the text or the caret changed
bool area_edit(TextArea& area, Key pressed, std::size_t page);

/// Puts the caret at the text's start or its end.
///
/// @param[in,out] area the area
/// @param last true for the end
void area_end(TextArea& area, bool last) noexcept;

/// Scrolls an area so that the caret's line is among the lines shown.
///
/// @param[in,out] area the area; `top` changes
/// @param rows how many lines show; 0 shows none and leaves it
void area_show(TextArea& area, std::size_t rows) noexcept;

/// Finds words in an area, ignoring the case of ASCII letters.
///
/// Forward, the first place at or after `from` where the words start;
/// backward, the last place before `from`. The search goes round the text's
/// end to its other end once. Words do not span a line break.
///
/// @param area the area
/// @param words the words; empty finds nothing
/// @param from where the search starts
/// @param forward true to search toward the end
/// @return where the words start, or none
[[nodiscard]] std::optional<AreaPlace>
area_find(const TextArea& area, std::string_view words, AreaPlace from, bool forward);

} // namespace oa::ui::kit
