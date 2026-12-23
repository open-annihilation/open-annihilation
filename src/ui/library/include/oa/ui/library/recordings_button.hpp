// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The round button with a roll of film that a game's own screen wears to open
// the Library on its recordings. The game says where it stands, takes the
// presses and lays the picture over its frame.
#pragma once

#include "oa/ui/kit/looks.hpp"
#include "oa/ui/paint/painter.hpp"

namespace oa::ui::library {

/// The button's width and height, in pixels.
inline constexpr int recordings_button_side = 54;

/// Draws the Recordings button.
///
/// @param state whether the pointer is over it or holds it
/// @return the picture, recordings_button_side pixels a side; a pixel outside
///     the button is clear
[[nodiscard]] paint::Canvas draw_recordings_button(kit::OaButtonState state);

} // namespace oa::ui::library
