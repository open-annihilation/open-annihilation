// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The menu drawn over a battle while a recording is playing.
#pragma once

#include "oa/formats/gui.hpp"

#include <stdint.h>
#include <span>

namespace oa::kingdoms::ui::screens_hud {

/// One filled or outlined rectangle drawn on the playback menu.
struct ReplayMark {
    int x{};
    int y{};
    int width{};
    int height{};
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    /// True paints the whole rectangle. False paints its one-pixel border.
    bool filled{};
};

/// The rectangles that mark the playback menu's settings button.
///
/// @return the marks, in draw order, valid for the process
[[nodiscard]] std::span<const ReplayMark> replay_marks() noexcept;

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
/// Exit reads Stop watching. Diplomacy and Control cannot be pressed. A
/// settings button is added at the first mark. The other controls stay where
/// the menu file placed them.
///
/// @param panel the loaded multiplayer pause menu
/// @return false when Exit, Diplomacy or Control is missing
[[nodiscard]] bool prepare_replay(formats::gui::Widget& panel);

} // namespace oa::kingdoms::ui::screens_hud
