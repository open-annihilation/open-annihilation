// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms screen shell. The first screen is the main menu.
#pragma once

#include "oa/formats/gui.hpp"

#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::shell {

/// The main menu screen in the installation's archives.
inline constexpr std::string_view main_menu_resource = "guis/mainmenu1.gui";

/// A screen opened from its controls. The main menu is named MainMenu and
/// then names Version, PlayComputer, PlayStory, Options, PlayPlayer,
/// HelpText, Exit and Credits, in that order and no others.
struct OpenedScreen {
    /// True when the controls are the main menu's.
    bool main_menu{false};
    /// Width of the first root control, in the screen's pixels.
    int32_t width{0};
    /// Height of the first root control, in the screen's pixels.
    int32_t height{0};
    /// Control names, root first, then each control's children. Empty names
    /// are left out.
    std::vector<std::string> controls{};
};

/// Opens a parsed screen and reports whether it is the main menu.
///
/// @param document the screen
/// @return the opened screen
[[nodiscard]] OpenedScreen open_screen(const oa::formats::gui::Document& document);

/// Writes the main menu: the line `main menu`, then one control name per line.
///
/// A screen that is not the main menu writes nothing.
///
/// @param out where the report is written
/// @param screen the screen `open_screen` returned
void write_menu(std::ostream& out, const OpenedScreen& screen);

} // namespace oa::kingdoms::ui::shell
