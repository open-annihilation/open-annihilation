// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starts Kingdoms: its name, its archives and the main menu. The intro is
// not played, the menu is not drawn, and the start says what it cannot do.
// An option it cannot honour is refused before anything is read.
#pragma once

#include "oa/app/shell/game_starts.hpp"

#include <filesystem>
#include <span>
#include <string_view>

namespace oa::kingdoms::app {

/// What one start of Kingdoms is asked to do. The start plays no intro and
/// opens no audio device, so `--skip-intro` and `--mute` change nothing.
struct Launch {
    /// The installation folder. Empty reads OA_KINGDOMS_GAME_DIR.
    std::filesystem::path folder{};
};

/// Starts Kingdoms, reaches the main menu and prints that, then returns.
///
/// The report goes to standard output: the game's name, how many archives
/// were mounted, the line `main menu`, the menu's controls, and what this
/// start cannot do. No window is opened. A start that cannot reach the menu
/// writes the reason to standard error and prints nothing.
///
/// @param launch the folder
/// @return 0 when the main menu was reached, 1 when it was not
[[nodiscard]] int run(const Launch& launch);

/// The options this start honours: `--game`, `--game-dir`, `--skip-intro`,
/// `--mute` and `--preferences-file`. It plays no intro, opens no audio
/// device and opens no preferences, so the last three change nothing.
///
/// @return the options, valid for the process
[[nodiscard]] std::span<const std::string_view> honoured_options() noexcept;

/// Starts Kingdoms from what the command line gave.
///
/// The first command word that is not one of honoured_options() ends the
/// start: standard error names it, nothing is read and the status is 2.
/// Otherwise the folder goes to run().
///
/// @param facts the folder and the command words
/// @return 2 when an option was refused, else what run() returns
[[nodiscard]] int start_from_command_line(const oa::app::GameStartFacts& facts);

} // namespace oa::kingdoms::app
