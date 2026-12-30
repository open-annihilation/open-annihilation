// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// English texts the first-run setup passes to the interface catalogue. oa-tool joins
// this list with the other modules' lists.

#pragma once

#include <string_view>

namespace oa::ui::first_run {

/// English texts this module passes to the interface catalogue
/// (oa/data/languages/interface_text.hpp). oa-tool sorts the modules'
/// lists together and keeps one of each text.
inline constexpr std::string_view interface_words[] = {
    "A random number, made when you first download something. Each site you download from gets its "
    "own, and only when you download from it. Turn it off in Settings and OA forgets it, and "
    "downloads from that site stop.",
    "Active",
    "Back",
    "Built in",
    "Cancel download",
    "Checking…",
    "Choose your language.",
    "Couldn't download",
    "Downloading",
    "Downloads are off, so language packs stay offline.",
    "Downloads and updates",
    "Get",
    "Get language packs, mods and map packs from Core Prime.",
    "Installed",
    "Library",
    "OA checks for updates by itself, and you can download from Core Prime.",
    "OA checks for updates when it starts and when the Library opens.",
    "OA does not check for updates, and downloads from Core Prime are off. You can turn them on in "
    "Settings.",
    "Next",
    "Not now",
    "ONLINE",
    "ONLINE FEATURES",
    "Offline",
    "Open Annihilation",
    "Open Annihilation's own settings: controls, graphics, the interface's size, downloads and "
    "your files.",
    "Previous",
    "Retry",
    "Settings",
    "Skip",
    "Start playing",
    "Switch games here. Get, update and switch mods, map packs and languages. A number shows "
    "how many packages you have added, besides the expansions copied with your game.",
    "THE MAIN MENU",
    "The Library is where you get mods, map packs and languages. Settings is where you change how "
    "Open Annihilation looks and plays. Everything else on this menu is the game's own.",
    "The catalogue could not be read, so language packs stay offline.",
    "Turn on online features",
    "Two buttons for everything Open Annihilation adds",
    "WELCOME",
    "Welcome",
    "A continues. B goes back.",
    "COPYING",
    "Check again",
    "Continue",
    "Copies go to Documents › Open Annihilation",
    "Copy again from…",
    "Copy the game",
    "Copying Total Annihilation",
    "Copying Total Annihilation: Kingdoms",
    "Copying {name}",
    "{name} is ready",
    "From {place}…",
    "GAME CONTENT",
    "Game Content",
    "If OA stops, the copy carries on from here next time.",
    "Locate Total Annihilation Game Files",
    "Nothing is installed and your files are not changed.",
    "OA copies the game once. The installation is left as it is.",
    "OA plays from its own copy in Documents ›\u00a0Open Annihilation. The installation is not "
    "used or "
    "changed.",
    "Open folder",
    "Pause",
    "Quit",
    "Setup",
    "THE GAME",
    "To Documents › Open Annihilation › Kingdoms",
    "Welcome to Open Annihilation",
    "Your install ID",
    "not added",
    "of",
    "{done} of {total} · {percent}%",
    "{step} · {index} OF {count}",
    "And {n} more; the log has them all.",
    "Choose another place",
    "Open Annihilation needs a fresh Total Annihilation install, without mods, to set up its copy. "
    "Nothing has been copied. Choose another place to copy from.",
    "Some of its files are not the size they are in Total Annihilation 3.1c and its expansions. A "
    "mod or another program may have changed them.",
    "Your Total Annihilation has been changed",
    "Open Annihilation needs a fresh Kingdoms install, without mods, to set up its copy. Nothing "
    "has been copied. Choose another place to copy from.",
    "Some of its files are not the size they are in Kingdoms 4.0 and The Iron Plague. A mod or "
    "another program may have changed them.",
    "Your Kingdoms has been changed",
    "{file}, from {bundle}, is {size} bytes. It should be {expected}.",
    "Choose Your Games",
    "Tick each game to set up. A game left out can be added later.",
    "Copy from a disc or installer",
    "Play the demo",
    "Choose the folder the game is installed in.",
    "Plays from {folder}",
    "Reading the list of languages…",
    "The demo is ready to play.",
    "Library › Games can set it up later.",
    "Cancel",
    "Locate…",
    "Press Locate… to find {game}.",
    "Press Play the demo to get the demo of {game}.",
    "The copy is starting.",
    "Tick a game to go on.",
    "Wait for the check of the copy.",
    "Wait for the demo of {game} to download.",
    "Wait for the language to download, or cancel it.",
    "Add another…",
    "Application",
    "Checking the files… {percent}%",
    "Choose the disc, the installer or the folder to copy it from.",
    "Choose where to copy from…",
    "Copies go to Documents › Open Annihilation · {size} in all",
    "Copy the games",
    "Demo installer",
    "Disk image",
    "Every file was checked.",
    "Folder",
    "Game {n} of {count}",
    "GOG installer",
    "Installer",
    "Opening {place}…",
    "Other languages download from Core Prime.",
    "Press {button} to find {game}.",
    "THE GAMES",
    "The first download makes a random install ID, which a later step explains.",
    "To Games and Expansions in Documents › Open Annihilation",
    "Total Annihilation is ready",
    "Total Annihilation: Kingdoms is ready",
    "{game} is next.",
    "{size} copied",
    "Paused",
};

} // namespace oa::ui::first_run
