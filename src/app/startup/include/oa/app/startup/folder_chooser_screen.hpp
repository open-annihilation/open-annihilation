// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The in-engine game folder chooser on the game's window: the folders found
// on this machine, a folder browser driven by touch, a gamepad, the keys or
// the pointer, the 1997 demo's folder and, outside Steam's Game Mode, the
// desktop's folder dialog (src/ui/folder-chooser holds its model).
#pragma once

#include "oa/app/shell/start_options.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/ui/kit/theme.hpp"
#include <SDL3/SDL.h>
#include <filesystem>
#include <functional>
#include <optional>
#include <string_view>

namespace oa::app {

class RendererHost;

/// A place of a game, to copy it from or to play it there, as the chooser asks for it.
struct PlaceAsk {
    std::string_view game{};    ///< the game's id in the content table
    std::string_view title{};   ///< what is asked for, by the game's name; a catalogue text
    std::string_view wanted{};  ///< what to choose, a catalogue text
    std::string_view refusal{}; ///< said over a place that is refused, a catalogue text
    bool files{};               ///< a disk image or an installer will do, not only a folder
    /// The title of the system's folder dialog, a catalogue text. The chooser offers that dialog
    /// as a button outside Steam's Game Mode; empty: it does not.
    std::string_view dialog_title{};
    /// Tells whether the game can be copied from a place, or played there.
    std::function<bool(const std::filesystem::path&)> accepts{};
    /// The colours the chooser is drawn in; never null.
    const oa::ui::kit::Tones* tones{&oa::ui::kit::olive_tones};
};

/// How the chooser reaches the game's window, which opens on first use.
struct FolderChooserDisplayHooks {
    void* context{};
    /// Opens the window if it is not open yet and returns it; null: no window can open.
    SDL_Window* (*window)(void* context){};
    /// Returns the window's renderer; null: none.
    SDL_Renderer* (*renderer)(void* context){};
    /// Returns what made the renderer, whose start-up frames the chooser counts; null: none.
    RendererHost* (*host)(void* context){};
    /// The colours the chooser is drawn in; never null.
    const oa::ui::kit::Tones* tones{&oa::ui::kit::olive_tones};
};

/// Returns whether the in-engine chooser may be shown: not unattended (unless a check asks),
/// the window can open, and no platform Game files import is offered.
///
/// @param options the parsed command line
/// @return whether resolution may ask for the chooser
[[nodiscard]] bool folder_chooser_offered(const StartOptions& options);

/// Shows the chooser while resolution asks for it (needed.chooser): found folders, the browser
/// driven by touch, a gamepad, the keys or the pointer, the 1997 demo's folder and, outside
/// Game Mode, the desktop's dialog; a pick is inspected (take_chosen_folder) and a refused one
/// comes back with its reason.
///
/// @param options the parsed command line
/// @param display how the chooser reaches the game's window
/// @param[in,out] needed why there is no folder; cleared once one is chosen
/// @param[out] game_directory the folder, once one is chosen
/// @return false when the player quit or the window closed
bool run_folder_chooser_until_resolved(
    const StartOptions& options,
    const FolderChooserDisplayHooks& display,
    GameFilesNeeded& needed,
    std::optional<GameDirectory>& game_directory
);

/// Shows the chooser for a place of a game: a folder, or a file it can be read out of when the
/// question takes one. A place that will not do is said, and the chooser stays.
///
/// @param options the parsed command line
/// @param window the window it is shown on
/// @param ask the game, and which places hold it
/// @return the place; empty after a cancel. A closed window's event is given back to the caller
[[nodiscard]] std::filesystem::path
run_place_chooser(const StartOptions& options, SDL_Window* window, const PlaceAsk& ask);

/// Builds a scratch home (Desktop, Documents, Downloads and a sparse Total Annihilation
/// next to a sparse Windows installer), opens the locator on that home's Games folder
/// with fixed places, moves the focus onto the install with Tab and chooses it. When
/// `picture` is set, writes that PNG of the desktop locator and a second PNG with
/// `-deck` in the name. Then asks for a place to copy the game from, which refuses the empty
/// Desktop and takes the install. It does not read the machine's own folders.
///
/// @param options the parsed command line; the scene is made under the user folder
/// @param display how the locator reaches the game's window
/// @param picture the desktop picture; empty writes none
/// @param ask how Total Annihilation is asked for when it is to be copied
/// @return true when the folder chosen is the staged install, both times
bool run_folder_chooser_key_check(
    const StartOptions& options,
    const FolderChooserDisplayHooks& display,
    const std::filesystem::path& picture,
    const PlaceAsk& ask
);

/// Paints the locator once for the text-fit check (--check-text-fit) over a scratch home
/// (Desktop, Documents, Downloads and Games) with fixed places, made under `scene_root` and
/// removed afterwards. It does not read the machine's own folders: one the system guards
/// would ask first and hold a run nobody watches.
///
/// @param options the parsed command line, with the text-fit check asked for
/// @param display how the locator reaches the game's window
/// @param needed why there is no folder, as the locator shows it
/// @param scene_root where the scratch home is made; replaced if it is already there
/// @return true when the home was made and the locator painted
bool run_folder_chooser_text_fit(
    const StartOptions& options,
    const FolderChooserDisplayHooks& display,
    const GameFilesNeeded& needed,
    const std::filesystem::path& scene_root
);

} // namespace oa::app
