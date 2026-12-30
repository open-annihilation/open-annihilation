// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The search for the game folder a start plays with the system's dialogs,
// and those dialogs for the windows that ask for a folder themselves.
#pragma once

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/shell/start_options.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

struct SDL_Window;

namespace oa::app {

/// Resolves the game folder with the native dialogs.
///
/// The request takes --game-dir and --choose-game-dir, and is unattended for
/// unattended runs, CI and a dummy or offscreen video driver. It carries the
/// platform's default folder and advice from the platform's hooks
/// (platform_hooks()). Without --game-dir it carries the folder stored in
/// the preferences file, which an unattended run reads only when
/// --preferences-file names it, so a scripted run never depends on the
/// player's own settings. A build without the native folder dialog
/// (OA_NATIVE_FOLDER_DIALOG off) offers none. The mod folder is
/// chosen_mod_directory()'s, and the profile is --mod's or the folders' own.
/// The demo's archive is unpacked to --data-dir, or else to the platform's
/// per-user data folder. The missing-folder notice takes the platform's
/// look-again button (PlatformHooks's game_folder_check_again), shown as a
/// message box with that one button. The Game files screen is offered when
/// `needed` is given, the platform brings game files in
/// (game_files_import_offered), --no-game-files-screen was not given, and
/// the run is not unattended unless it is --check-game-files. A run that is
/// not unattended and names no folder carries the folders found on this
/// machine (oa::platform::game_installs::find_candidates); the in-engine
/// chooser is offered when `needed` is given and folder_chooser_offered()
/// says so. The system's dialog asks on macOS, Windows and Linux; the
/// chooser comes before that dialog only in Steam's Game Mode
/// (oa::platform::running_in_steam_game_mode), or when the dialog cannot open.
///
/// @param options parsed command line
/// @param[out] needed non-null: the Game files screen may be offered, and is
///        filled as resolve_game_directory() fills it
/// @param defer_dialog true when the five-step setup will ask where the game
///        is, so this call opens no folder dialog, locator or Game files screen
/// @return as resolve_game_directory()
[[nodiscard]] std::optional<GameDirectory> find_game_directory(
    const StartOptions& options, GameFilesNeeded* needed = nullptr, bool defer_dialog = false
);

/// Opens the system's folder dialog for the in-engine chooser, a second time when the first
/// fails, as resolution does.
///
/// @param start the folder it opens at; empty: the system's choice
/// @param[out] chosen the folder picked
/// @param[out] error why no folder came back, for FolderPick::unavailable
/// @return what the dialog gave; unavailable where the build offers none
[[nodiscard]] FolderPick
pick_game_folder_with_dialog(const fs::path& start, fs::path* chosen, std::string* error);

/// Opens the system's folder dialog with a title of the caller's choosing.
///
/// The same dialog as `pick_game_folder_with_dialog`, opened on `start`. A
/// build without the system dialog returns `FolderPick::unavailable` and
/// leaves `chosen` alone. Cancelling leaves it alone too.
///
/// @param start the folder it opens at; empty: the system's choice
/// @param title the dialog's title
/// @param[out] chosen the folder picked
/// @param[out] error why no folder came back, for FolderPick::unavailable
/// @param window the game's window, when one exists; none before the window does
/// @param file choose one file instead of a folder
/// @return what the dialog gave; unavailable where the build offers none
[[nodiscard]] FolderPick pick_folder_with_dialog(
    const fs::path& start,
    std::string_view title,
    fs::path* chosen,
    std::string* error,
    SDL_Window* window = nullptr,
    bool file = false
);

/// Inspects a folder the chooser picked and returns it as chosen (it is remembered) when it
/// can be played, with the mod folder and the data folder
/// find_game_directory() inspects with.
///
/// @param options the parsed command line (mod, data folder)
/// @param folder the folder
/// @param[out] problem why it cannot be played, in words for the player; may be null
/// @return the folder, or none
[[nodiscard]] std::optional<GameDirectory>
take_chosen_folder(const StartOptions& options, const fs::path& folder, std::string* problem);

} // namespace oa::app
