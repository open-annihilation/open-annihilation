// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// English texts the game switch passes to the interface catalogue. oa-tool joins
// this list with the other modules' lists.

#pragma once

#include <string_view>

namespace oa::ui::settings {

/// English texts this module passes to the interface catalogue
/// (oa/data/languages/interface_text.hpp). oa-tool sorts the modules'
/// lists together and keeps one of each text.
inline constexpr std::string_view interface_words[] = {
    "Atlas",
    "Common Tweaks",
    "Exit to the system",
    "Iron Plague",
    "Kingdoms closes. Total Annihilation starts at its main menu. Each game keeps its own "
    "settings, saved games and recordings.",
    "Kingdoms key bindings…",
    "Locate…",
    "Locked during a game. Switch games from the main menu.",
    "Not set up",
    "Off or Basic",
    "Open Annihilation settings",
    "Play this game",
    "Play Total Annihilation",
    "Play Total Annihilation: Kingdoms",
    "Record network games",
    "Set up…",
    "Switch to Total Annihilation?",
    "Switch to Total Annihilation: Kingdoms?",
    "The Iron Plague is not installed in this TA: Kingdoms folder. Creon, the "
    "Iron Plague campaign and its maps are not available, and games that allow "
    "Creon cannot be joined.",
    "The command line chose this run's game.",
    "Total Annihilation closes. Total Annihilation: Kingdoms starts at its main menu. Each "
    "game keeps its own settings, saved games and recordings.",
    "Total Annihilation: Kingdoms",
    "Total Annihilation's Library adds registries and mirrors. Both games use the same ones.",
    "You are playing {name}. Switch it off first with Switch off, then update it.",
    "You have a copy from somewhere else. Uninstall it, then try again.",
    "v4.0BB · GOG 30BB, the reference build",
};

} // namespace oa::ui::settings
