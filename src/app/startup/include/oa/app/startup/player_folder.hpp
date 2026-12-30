// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player's own folder at a start, and what a stopped install left there.
#pragma once

#include "oa/app/shell/start_options.hpp"

#include <filesystem>
#include <optional>

namespace oa::app {

/// Returns the player's own folder: the one the command line or the
/// preferences name, else the usual one.
///
/// @param options the parsed command line
/// @return the folder, or nothing when it cannot be chosen
[[nodiscard]] std::optional<std::filesystem::path> player_folder(const StartOptions& options);

/// Settles what a stopped install left in each kind's folder of the player's
/// own folder, before each run resolves the mod folder: a stop mid-change
/// may have moved the folder the settings play. The discard folders it found
/// are kept for the runtime to delete.
///
/// @param options the parsed command line
void recover_package_installs(const StartOptions& options);

/// Makes the change to the packages the game that has just closed was playing,
/// now that its archives are no longer open. The window keeps answering while
/// a rename is tried again.
void finish_package_changes();

} // namespace oa::app
