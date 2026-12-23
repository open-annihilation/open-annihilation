// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's button that starts the other game, and the lines a native
// check reads to find the layer's dialogs and the Library's rows.
#pragma once

#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/library/library.hpp"

#include <string_view>

namespace oa::ui::oa_layer {

/// Draws the button that starts the other game: a disc with that game's
/// short name.
///
/// @param canvas the menu's canvas
/// @param face the disc, in the canvas' points
/// @param state how it looks
/// @param name the other game's short name; empty draws no words
void draw_game_switch(
    const kit::Canvas& canvas,
    const kit::Rect& face,
    kit::OaButtonState state,
    std::string_view name
);

/// Tells whether a check asked for the lines below.
///
/// @return true when OA_NOTE_LIBRARY is set, and neither empty nor 0
[[nodiscard]] bool layer_notes_requested();

/// Writes where an open dialog and its controls lie, in the window's pixels,
/// what each control shows, the parts of one that take a press of their own,
/// and every line of text. Writes nothing unless a check asked.
///
/// @param name the dialog's screen
/// @param canvas what it is laid out on
/// @param place its place there
/// @param list its controls, in its own points
void note_dialog_place(
    std::string_view name,
    const kit::Viewport& canvas,
    const kit::Rect& place,
    const kit::DisplayList& list
);

/// Writes the Library's tabs and packages while its Mods or Maps tab can be
/// reached. Writes nothing unless a check asked.
///
/// @param list the screen's controls
/// @param model the Library
void note_library_tabs(const kit::DisplayList& list, const library::Library& model);

} // namespace oa::ui::oa_layer
