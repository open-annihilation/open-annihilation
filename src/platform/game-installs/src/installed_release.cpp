// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Finds a player's preferences, saved games and imported files where an
// installed release left them. Nothing here creates, renames or removes a file.
#include "oa/platform/preferences/identity.hpp"

#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"

#include <algorithm>
#include <string>
#include <system_error>

namespace oa::platform {
namespace {

/// Folds one ASCII letter.
///
/// @param byte a byte of a name
/// @return the byte, with A-Z made a-z
[[nodiscard]] char lower_ascii(unsigned char byte) noexcept {
    return byte >= 'A' && byte <= 'Z' ? static_cast<char>(byte - 'A' + 'a')
                                      : static_cast<char>(byte);
}

/// Tells whether two names are the same without regard to ASCII case.
///
/// @param left a name
/// @param right another name
/// @return true when they differ at most in ASCII capital letters
[[nodiscard]] bool same_name(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index)
        if (lower_ascii(static_cast<unsigned char>(left[index])) !=
            lower_ascii(static_cast<unsigned char>(right[index])))
            return false;
    return true;
}

/// Tells whether a file name ends with an extension, without regard to case.
///
/// @param name a file name
/// @param extension the extension, with its dot
/// @return true when it does
[[nodiscard]] bool has_extension(std::string_view name, std::string_view extension) noexcept {
    return name.size() >= extension.size() &&
           same_name(name.substr(name.size() - extension.size()), extension);
}

/// Returns the first preferences file of the usual places that exists.
///
/// @param home a home folder
/// @param game the game whose folder names to use
/// @return the file; empty when none exists
[[nodiscard]] std::filesystem::path
preferences_file(const std::filesystem::path& home, const GameIdentity& game) {
    const auto named = [&](const std::filesystem::path& folder) {
        return folder / std::string(game.preferences_file_name);
    };
    const std::filesystem::path candidates[]{
        named(home / "Library" / "Application Support" / std::string(game.apple_support_folder)),
        named(
            home / "Library" / "Application Support" /
            std::string(game.earlier_apple_support_folder)
        ),
        named(
            home / "AppData" / "Local" / std::string(game.windows_publisher_folder) /
            std::string(game.user_folder_name)
        ),
        named(home / ".config" / std::string(game.preference_namespace)),
    };
    for (const auto& candidate : candidates) {
        std::error_code error;
        if (std::filesystem::is_regular_file(candidate, error))
            return candidate;
    }
    return {};
}

/// Returns the player's folder: the absolute folder the preferences name, or
/// Documents and the game's user folder under `home`.
///
/// @param home a home folder
/// @param game the game
/// @param values the preferences; empty when there is no file
/// @return the folder, which may not exist
[[nodiscard]] std::filesystem::path user_folder_of(
    const std::filesystem::path& home, const GameIdentity& game, const preferences::Values& values
) {
    const auto named = values.find(std::string(game.user_folder_preference));
    if (named != values.end() && !named->second.empty()) {
        const auto chosen = path_from_utf8(named->second);
        std::error_code error;
        if (chosen.is_absolute() && std::filesystem::is_directory(chosen, error))
            return chosen;
    }
    std::filesystem::path folder = home / std::string(game.documents_user_folder);
    if (!game.user_subfolder.empty())
        folder /= std::string(game.user_subfolder);
    return folder;
}

/// Lists saved games directly in Saves and one folder down, the loose files
/// of an earlier release and a mod's folder alike.
///
/// @param user_folder the player's folder
/// @param game the game
/// @return the files, in path order
[[nodiscard]] std::vector<std::filesystem::path>
saved_games(const std::filesystem::path& user_folder, const GameIdentity& game) {
    std::vector<std::filesystem::path> found;
    const auto saves = user_folder / std::string(game.saves_folder);
    std::error_code error;
    if (!std::filesystem::is_directory(saves, error))
        return found;
    const auto take = [&](const std::filesystem::path& file) {
        std::error_code file_error;
        if (std::filesystem::is_regular_file(file, file_error) &&
            has_extension(path_to_utf8(file.filename()), game.saved_game_extension))
            found.push_back(file);
    };
    for (const auto& entry : std::filesystem::directory_iterator(saves, error)) {
        if (error)
            break;
        take(entry.path());
        std::error_code nested_error;
        if (!std::filesystem::is_directory(entry.path(), nested_error))
            continue;
        for (const auto& nested : std::filesystem::directory_iterator(entry.path(), nested_error)) {
            if (nested_error)
                break;
            take(nested.path());
        }
    }
    std::sort(found.begin(), found.end());
    return found;
}

/// Adds the marker file directly in `folder` when that folder holds it.
///
/// @param folder a game folder
/// @param marker the marker archive's name
/// @param[out] found the files already collected
void add_marker(
    const std::filesystem::path& folder,
    std::string_view marker,
    std::vector<std::filesystem::path>& found
) {
    std::error_code error;
    if (folder.empty() || !std::filesystem::is_directory(folder, error))
        return;
    for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
        if (error)
            return;
        std::error_code file_error;
        if (!std::filesystem::is_regular_file(entry.path(), file_error))
            continue;
        if (same_name(path_to_utf8(entry.path().filename()), marker))
            found.push_back(entry.path());
    }
}

/// Lists imported game files: the marker in the remembered folder, and the
/// files directly inside each managed copy under Games.
///
/// @param user_folder the player's folder
/// @param game the game
/// @param values the preferences
/// @return the files, in path order
[[nodiscard]] std::vector<std::filesystem::path> imported_files(
    const std::filesystem::path& user_folder,
    const GameIdentity& game,
    const preferences::Values& values
) {
    std::vector<std::filesystem::path> found;
    const auto remembered = values.find(std::string(game.install_folder_preference));
    if (remembered != values.end() && !remembered->second.empty())
        add_marker(path_from_utf8(remembered->second), game.marker_file, found);
    const auto games = user_folder / std::string(game.managed_games_folder);
    std::error_code error;
    if (std::filesystem::is_directory(games, error)) {
        for (const auto& copy : std::filesystem::directory_iterator(games, error)) {
            if (error)
                break;
            std::error_code copy_error;
            if (!std::filesystem::is_directory(copy.path(), copy_error))
                continue;
            for (const auto& file : std::filesystem::directory_iterator(copy.path(), copy_error)) {
                if (copy_error)
                    break;
                std::error_code file_error;
                if (std::filesystem::is_regular_file(file.path(), file_error))
                    found.push_back(file.path());
            }
        }
    }
    std::sort(found.begin(), found.end());
    return found;
}

} // namespace

InstalledRelease
find_installed_release(const std::filesystem::path& home, const GameIdentity& game) {
    InstalledRelease release;
    release.preferences_file = preferences_file(home, game);
    preferences::Values values;
    if (!release.preferences_file.empty())
        values = preferences::load(release.preferences_file);
    release.user_folder = user_folder_of(home, game, values);
    release.saves = saved_games(release.user_folder, game);
    release.imported_files = imported_files(release.user_folder, game, values);
    return release;
}

} // namespace oa::platform
