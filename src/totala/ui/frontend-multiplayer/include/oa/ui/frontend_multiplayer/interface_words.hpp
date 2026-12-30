// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// English texts Get Map passes to the interface catalogue. oa-tool joins
// this list with the other modules' lists.

#pragma once

#include <string_view>

namespace oa::ui::frontend_multiplayer {

/// English texts this module passes to the interface catalogue
/// (oa/data/languages/interface_text.hpp). oa-tool sorts the modules'
/// lists together and keeps one of each text.
inline constexpr std::string_view interface_words[] = {
    "*** The launch gives a computer player side {side}, which computer players cannot take in "
    "this "
    "game.",
    "*** The launch names side {side}, which this game does not have.",
    "*** This game is Open Annihilation only, and unranked.",
    "*** You do not have {names}.",
    "*** You do not have {names}. GET MUTATORS downloads them from {registry}.",
    "*** You do not have {name}.",
    "*** You do not have {name}. GET MUTATORS downloads it from {registry}.",
    "*** {host} turned mutators off.",
    "*** {host} turned on mutators: {list}",
    "*** {list}",
    "*** Enhanced Mode is Revision {n}: {player}'s game has no later revision.",
    "*** Enhanced Mode is off: {player}'s game doesn't have it.",
    "*** Enhanced Mode rules differ. Every player must use the same mod and match rules.",
    "*** Enhanced Mode: Off.",
    "*** Enhanced Mode: Revision {n}.",
    "*** {player} chose a side this game does not have.",
    "*** {player} does not have {name}.",
    "*** {player} needs a newer Open Annihilation for this mod.",
    "*** {player} plays Total Annihilation 3.1c and cannot join a game with mutators.",
    "*** {player} plays Total Annihilation 3.1c, which cannot play a mod with more than 256 weapon "
    "types.",
    "*** {player} plays Total Annihilation 3.1c, which cannot play a mod with more than five "
    "sides.",
    "*** {player} plays Total Annihilation 3.1c, which cannot play with mutators.",
    "Add {registry} to get {pack}",
    "CANCEL",
    "COMMANDER",
    "Cancel",
    "Couldn't get {pack}: {reason}",
    "Different from the host: a file does not match.",
    "Different from the host: another base game ({name}).",
    "Different from the host: another release of {name}.",
    "Different from the host: no {name}.",
    "Different from the host: {name} is on.",
    "Expansions",
    "Downloading {pack} · {done} of {size}",
    "Downloads are off.",
    "Downloads from {registry} are off (Settings › Downloads).",
    "Easy",
    "GET MAP",
    "GET MUTATORS",
    "Getting {name}: {percent}%",
    "Hard",
    "LOAD",
    "Medium",
    "Mod",
    "Mutators",
    "Mutators:",
    "Only the host can change Enhanced Mode.",
    "OK",
    "Off",
    "Open Annihilation",
    "PLAYERS",
    "PREV",
    "Platform",
    "Previous",
    "Ready once {name} is here",
    "Revision {n}",
    "Rules",
    "SELECT",
    "SETTINGS",
    "SIZE",
    "The game cannot start until the content matches.",
    "The game cannot start until the host turns it on, or {player} turns it off.",
    "The game cannot start until {player} gets it, or the host turns it off.",
    "The game cannot start until {player} turns it on, or the host turns it off.",
    "The host's release of {pack} is no longer offered by {registry}.",
    "The launch keeps Enhanced Mode off.",
    "This mod needs every player on Open Annihilation. The host plays Total Annihilation 3.1c.",
    "Total Annihilation 3.1c",
    "UPDATE",
    "View",
    "VIEW…",
    "Waiting for {player}: {name}",
    "You have release {mine} of {pack}; the host plays release {theirs}.",
    "cannot check",
    "check expired",
    "install failed",
    "no downloads",
    "no space",
    "not offered",
    "not written",
    "refused",
    "unreachable",
    "wrong file",
    "wrong size",
    "{item} ✓",
    "{item}: another release here",
    "{item}: not installed",
    "{name}: not offered.",
    "{name}: {problem}",
    "{registry}: downloads off.",
    "{pack} {version} · {size} from {registry}",
    "{player}'s game doesn't have it.",
    "{player}'s game has no later revision.",
    "*** {player}'s game files differ from Total Annihilation's; they must repair them before this "
    "battle can start.",
    "*** Your game files differ from Total Annihilation's, so this battle cannot start. Leave it "
    "and repair them in Settings › Game Content.",
    "*** {units} differs on {player}'s machine and can't be built in this battle.",
    "*** {units} differ on {player}'s machine and can't be built in this battle.",
    "*** {units} differs between {first}'s and {second}'s machines and can't be built in this "
    "battle.",
    "*** {units} differ between {first}'s and {second}'s machines and can't be built in this "
    "battle.",
    "*** {units} differs between {count} players' machines and can't be built in this battle.",
    "*** {units} differ between {count} players' machines and can't be built in this battle.",
    "*** {player} plays {mod}, but the host, {host}, plays {hostmod}. Choose the same mod on both "
    "machines.",
    "Total Annihilation without a mod",
    "1 other unit",
    "{count} other units",
    "{list} and {last}",
    "a player who left",
    "*** Press START again to start anyway. Those units stay unavailable in this battle.",
    "will be rejected in %d seconds",
};

} // namespace oa::ui::frontend_multiplayer
