// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pictures of the Repeat and Pause buttons (orders.factory-repeat) for a
// panel whose files bring none, made from the panel's own Cloak button: its
// blank face, its first lamp, and a word in the lettering of the game's
// buttons.
#pragma once

#include "oa/formats/fnt.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/present/picture_captions.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::app {

/// Pictures a Repeat or Pause button has: off, on and mixed, each followed by
/// the same with the button held down.
inline constexpr std::size_t factory_button_pictures = 6;

/// Picks the picture of a Repeat or Pause button.
///
/// Art with fewer pictures than off, on and mixed with their held twins shows
/// one picture a state.
///
/// @param state 0 off, 1 on, 2 mixed
/// @param held the button is held down
/// @param pictures the art's pictures
/// @return the picture; 0 when the art has none for the state
[[nodiscard]] std::size_t
factory_button_picture(std::size_t state, bool held, std::size_t pictures) noexcept;

/// Makes the pictures of a Repeat or Pause button.
///
/// The Cloak button shows its left lamp lit in its first picture, dark in its
/// second and dimmed in its third, and its fourth is the face with no word.
/// The button made is that face, cut to `width`, with one lamp at its right
/// end: dark for off, lit for on, dimmed for mixed.
///
/// @param name the sequence's name
/// @param cloak the panel's Cloak button
/// @param palette the game palette: 256 entries of 4 bytes
/// @param width the button's columns
/// @param word the word on it, in UTF-8
/// @param draw draws the word
/// @return the pictures; empty when the Cloak button is not drawn that way,
///         or is narrower than the button
[[nodiscard]] std::optional<formats::gaf::Sequence> make_factory_button(
    std::string name,
    const formats::gaf::Sequence& cloak,
    std::span<const uint8_t> palette,
    uint16_t width,
    std::string_view word,
    const present::CaptionDraw& draw
);

/// Draws a word as the game's order buttons are lettered, from a font of its
/// own in the same style.
///
/// The buttons' letters are 9 rows high and stand wider apart than the font's.
/// Rows that repeat the one above them are left out until the word is that
/// high.
///
/// @param font the font
/// @param word the word
/// @return its pixels; empty when the font lacks one of its characters or the
///         word has none
[[nodiscard]] std::optional<present::CaptionLine>
button_line(const formats::fnt::Font& font, std::string_view word);

} // namespace oa::app
