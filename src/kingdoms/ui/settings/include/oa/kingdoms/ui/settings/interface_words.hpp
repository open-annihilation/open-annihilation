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
    "Atlas of Darien",
    "Both games, and the mods, maps and other extras you add to them.",
    "Change…",
    "Choose the folder Total Annihilation is in to play both games.",
    "Could not read the key file.",
    "Could not save the key file.",
    "Creon, the Iron Plague campaign and its maps are available.",
    "Exit to the system",
    "GAMES",
    "Games",
    "Installed",
    "Iron Plague",
    "Kingdoms closes. Total Annihilation starts at its main menu. Each game keeps its own "
    "settings, saved games and recordings.",
    "Kingdoms folder",
    "Kingdoms key bindings",
    "Kingdoms' own key table, which gives its orders and menus their keys.",
    "Library",
    "Locate…",
    "Locked during a game. Switch games from the main menu.",
    "MODS",
    "Mods",
    "Mods folder",
    "No Mod",
    "Not installed",
    "Not set up",
    "Off or Basic",
    "Open",
    "Open Annihilation settings",
    "Open folder",
    "Play",
    "Play another copy of the game. Kingdoms starts again from the folder you choose.",
    "Play another copy of Total Annihilation.",
    "Play this game",
    "Play Total Annihilation",
    "Play Total Annihilation: Kingdoms",
    "Record network games",
    "Recordings",
    "Rules",
    "Set up…",
    "Speech",
    "Switch to Total Annihilation?",
    "Switch to Total Annihilation: Kingdoms?",
    "The game's own pages about Darien, its kingdoms and its places.",
    "The game's own rules, as 4.0BB plays them.",
    "The Iron Plague is not installed in this TA: Kingdoms folder. Creon, the "
    "Iron Plague campaign and its maps are not available, and games that allow "
    "Creon cannot be joined.",
    "The Kingdoms mods in this folder are the choices of Rules.",
    "The language your copy of the game speaks.",
    "The language your copy of the game speaks. What it lacks is in English.",
    "This start was told which folder to play from. Start Open Annihilation from its own icon to "
    "choose another.",
    "To set it up, go to the main menu and choose the game's folder in Settings.",
    "To set it up, start Open Annihilation from its own icon and choose the game's folder here.",
    "Total Annihilation",
    "Total Annihilation closes. Total Annihilation: Kingdoms starts at its main menu. Each "
    "game keeps its own settings, saved games and recordings.",
    "Total Annihilation folder",
    "Total Annihilation: Kingdoms",
    "Total Annihilation's Library adds registries and mirrors. Both games use the same ones.",
    "You already have this version or a later one.",
    "You are playing {name}. Switch it off first with Switch off, then update it.",
    "You have a copy from somewhere else. Uninstall it, then try again.",
    "v4.0BB · GOG 30BB, the reference build",
    "Your network games, recorded so that you can watch them again.",
};

} // namespace oa::ui::settings
