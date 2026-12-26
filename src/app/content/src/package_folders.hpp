// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the Library's list and its changes both ask of a package's folder.
#pragma once

#include "oa/ui/library/library.hpp"

#include <filesystem>
#include <string_view>
#include <vector>

namespace oa::app::content {

/// The profile game a mod is resolved for. Empty keeps the installer's default.
///
/// @param inputs the Library's inputs
/// @return tak-30bb while Kingdoms is showing, otherwise empty
[[nodiscard]] std::string_view profile_game(const ui::library::Inputs& inputs);

/// Tells whether two folders are the same place. An empty path is never a folder.
///
/// @param left one folder
/// @param right the other
/// @return true when both name one folder
[[nodiscard]] bool
one_folder(const std::filesystem::path& left, const std::filesystem::path& right);

/// Checks the kept mod against the game that would load it.
///
/// @param folder the installed mod
/// @param game_folder where the game's files are
/// @param game the game's profile id
/// @return true if the kept copy has a profile the game can play
[[nodiscard]] bool playable_backup(
    const std::filesystem::path& folder,
    const std::filesystem::path& game_folder,
    std::string_view game
);

/// Deletes the folders a change left to be removed.
///
/// @param folders those folders
void discard_folders(const std::vector<std::filesystem::path>& folders);

} // namespace oa::app::content
