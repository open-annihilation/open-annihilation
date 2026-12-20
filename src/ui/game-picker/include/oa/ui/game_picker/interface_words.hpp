// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// English texts the game picker passes to the interface catalogue.
#pragma once

#include <string_view>

namespace oa::ui::game_picker {

/// English texts this module passes to the interface catalogue
/// (oa/data/languages/interface_text.hpp).
inline constexpr std::string_view interface_words[] = {
    "Choose a game",
    "Demo only",
    "Found",
    "Found at {folder}",
    "Locate…",
    "Not found",
    "Play",
    "Play the Demo",
    "Point at your installed game folder, or play the demo.",
    "Set up…",
    "Switch games any time from the main menu or from Settings.",
    "Total Annihilation",
    "Total Annihilation: Kingdoms",
};

} // namespace oa::ui::game_picker
