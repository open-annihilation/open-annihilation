// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text in any script, broken or cut to the room a War Room dialogue has for it.
#pragma once

#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::screens_multiplayer {

/// Measures a line of text in pixels.
using Measure = std::function<int32_t(const std::string&)>;

/// Breaks text into rows no wider than `width`, at spaces where it can.
///
/// A line feed starts a row, and a word wider than a row is cut between
/// characters.
///
/// @param text UTF-8 text
/// @param width the widest row, in pixels
/// @param measure measures a row
/// @return the rows, at least one
[[nodiscard]] std::vector<std::string>
wrap_text(std::string_view text, int32_t width, const Measure& measure);

/// Returns the start of `text` that fits in `width` pixels, as a list row shows a long name.
///
/// @param text UTF-8 text
/// @param width the room there is
/// @param measure measures a row
/// @return the longest fitting start, cut between characters
[[nodiscard]] std::string
fitting_start(std::string_view text, int32_t width, const Measure& measure);

/// What an entry shows of its text.
struct EntryView {
    std::string text{}; ///< the part in view
    int32_t caret{};    ///< columns from the part's left edge to the caret
};

/// Returns the part of an entry's text around its caret that fits in the entry.
///
/// The text in front of the caret is cut at its start, and the rest at its end.
///
/// @param text UTF-8 text
/// @param caret bytes before the caret
/// @param width the room there is
/// @param measure measures a row
/// @return the part, cut between characters
[[nodiscard]] EntryView
entry_view(std::string_view text, std::size_t caret, int32_t width, const Measure& measure);

/// Types one character in an entry.
///
/// @param[in,out] entry the entry
/// @param character its UTF-8 bytes
/// @param limit the most characters the entry holds
/// @param[in,out] caret where it goes
void type_character(
    formats::gui::Widget& entry,
    std::string_view character,
    std::size_t limit,
    gui::panel::Caret& caret
);

/// Rubs out a whole character of an entry, or moves its caret past whole characters.
///
/// @param[in,out] entry the entry
/// @param key Backspace, Delete, Left, Right, Home or End as the toolkit numbers them
/// @param limit the most characters the entry holds
/// @param[in,out] caret where the key acts
void edit_character(
    formats::gui::Widget& entry, int32_t key, std::size_t limit, gui::panel::Caret& caret
);

} // namespace oa::kingdoms::ui::screens_multiplayer
