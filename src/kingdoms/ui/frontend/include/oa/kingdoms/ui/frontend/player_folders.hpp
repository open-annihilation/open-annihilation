// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The players' folders: one folder for each player, with that player's
// campaign progress and saved chapters.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::frontend::players {

/// Where players are kept. A player found in both places is one player.
struct Folders {
    /// The engine's own folder. Everything new is written here.
    std::filesystem::path own{};
    /// The SavedGames folder of the game's installation, only ever read. Empty for none.
    std::filesystem::path installed{};
};

/// Tells whether a name can be a single visible folder on every host.
/// @param name a player's name
/// @return false for an empty or hidden name and for one no folder can have
[[nodiscard]] bool valid_name(std::string_view name);

/// Tells whether a path is a folder and not a link to one.
/// @param folder path to look at
/// @return false for a link, a file or nothing
[[nodiscard]] bool plain_folder(const std::filesystem::path& folder);

/// Finds a player's folder, or a file in one, whatever case its name is written in.
/// @param players folder that holds one folder for each player
/// @param name the player's name
/// @return the folder found, or the path a new one takes
[[nodiscard]] std::filesystem::path
folder_of(const std::filesystem::path& players, std::string_view name);

/// Makes a player's folder unless it is there. Never follows a link.
/// @param players folder that holds one folder for each player; empty makes nothing
/// @param name the player's name
/// @return false when the name is not valid or the folder cannot be made
[[nodiscard]] bool make_folder(const std::filesystem::path& players, std::string_view name);

/// Sets a player's folder aside under a new hidden folder. Its files can be
/// brought back by hand, and a later player of that name starts afresh.
/// @param players folder that holds one folder for each player; empty does nothing
/// @param name the player's name
/// @return false when there is no such folder or it cannot be moved
[[nodiscard]] bool retire_folder(const std::filesystem::path& players, std::string_view name);

/// Deletes a player. The own folder is set aside. The installation stays as it
/// is, and a hidden folder of the player's name remembers that the player there
/// is not to be shown again.
/// @param folders the players' two places
/// @param name the player's name
/// @return false when the player could not be deleted
[[nodiscard]] bool remove_player(const Folders& folders, std::string_view name);

/// Campaign capitalises each word. Skirmish keeps the spelling on disk.
enum class NameStyle { capitalised, as_stored };

/// Lists the players of both places in the order of the alphabet, each once.
/// @param folders the players' two places
/// @param style how to show each name
/// @return names as the game shows them
[[nodiscard]] std::vector<std::string>
names(const Folders& folders, NameStyle style = NameStyle::capitalised);

/// Puts a name in its place in a list, unless the list has it in any case.
/// @param[in,out] list names in the order of the alphabet
/// @param name the player's name
/// @param style how to show the new name
void add_name(
    std::vector<std::string>& list, std::string_view name, NameStyle style = NameStyle::capitalised
);

/// Finds a player's folder in the installation.
/// @param folders the players' two places
/// @param name the player's name
/// @return the folder, which may not exist; empty without an installation and once the player was
///         deleted
[[nodiscard]] std::filesystem::path
installed_folder_of(const Folders& folders, std::string_view name);

/// Finds one file of a player in both places, the own one first.
/// @param folders the players' two places
/// @param name the player's name
/// @param file the file's name
/// @return the files there are; none from the installation once the player was deleted
[[nodiscard]] std::vector<std::filesystem::path>
files_of(const Folders& folders, std::string_view name, std::string_view file);

/// Writes the first letter of each word as a capital, as the game shows names.
/// @param[in,out] name terminated text
void capitalise(char* name);

} // namespace oa::kingdoms::ui::frontend::players
