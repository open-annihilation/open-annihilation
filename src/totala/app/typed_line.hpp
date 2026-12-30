// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A line of text a player types over a match or in the save dialog, with its
// caret: the chat line, a whiteboard marker's text and a save's name. The
// caret is kept as the bytes of the text after it, so that typing leaves it be.
#pragma once

#include "oa/present/typed_text.hpp"
#include "oa/ui/kit/input.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace oa::app {

/// Returns the part of a line before its caret.
///
/// @param text the line, UTF-8
/// @param after the bytes of the line after its caret
/// @return the part, a view of `text`
[[nodiscard]] std::string_view typed_line_before(std::string_view text, std::size_t after) noexcept;

/// Returns what a key does to a line being typed.
///
/// @param key the key
/// @return the editing key; none for a key that does not edit a line
[[nodiscard]] std::optional<oa::ui::kit::Key> typed_line_key(SDL_Keycode key) noexcept;

/// Applies an editing key to a line, as 3.1c's text field takes it.
///
/// Backspace and Delete take the character before and after the caret, Left
/// and Right move it by a character, and Home and End to the line's ends.
///
/// @param[in,out] text the line, UTF-8
/// @param[in,out] after the bytes of the line after its caret
/// @param key the editing key
void edit_typed_line(std::string& text, std::size_t& after, oa::ui::kit::Key key);

/// Returns the limits that keep a line's game text within a size.
///
/// @param bytes the most bytes of game text
/// @param utf8 whether game text is UTF-8; otherwise it holds a byte for each character
/// @return the limits on the line as typed
[[nodiscard]] oa::present::TypedLimits game_text_limits(std::size_t bytes, bool utf8) noexcept;

} // namespace oa::app
