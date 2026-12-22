// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The menu drawn over a battle while a recording is playing.
#pragma once

#include "oa/formats/gui.hpp"

namespace oa::kingdoms::ui::screens_hud {

/// The installed menu the playback menu is drawn from.
///
/// @return `f2menumultiplayer`
[[nodiscard]] const char* playback_art() noexcept;

/// The name of the playback menu.
///
/// @return `oa_f2menu_replay`
[[nodiscard]] const char* playback_name() noexcept;

/// Prepares the multiplayer pause menu for someone watching a recording.
///
/// Exit reads Stop watching. Diplomacy and Control cannot be pressed. Every
/// control stays where the menu file placed it.
///
/// @param panel the loaded multiplayer pause menu
/// @return false when Exit, Diplomacy or Control is missing
[[nodiscard]] bool prepare_replay(formats::gui::Widget& panel);

} // namespace oa::kingdoms::ui::screens_hud
