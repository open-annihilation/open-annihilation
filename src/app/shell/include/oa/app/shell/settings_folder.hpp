// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

namespace oa::app {

/// Chooses a game folder from Settings. Cancellation leaves the current
/// installation alone. Only an unavailable dialog opens the game locator.
///
/// @param window parent of the locator, null when there is no game window
/// @param needs_player the locator opens only when there is a player's folder
/// @param[out] problem why the picker failed, cleared when the locator takes over
/// @param desktop fills the choice and returns true for either a selection or cancellation
/// @param user_folder supplies the player's folder for Game files
/// @param locate runs the in-game chooser with that folder
/// @return the selected installation, empty on cancellation or failure
template <class Desktop, class UserFolder, class Locate>
[[nodiscard]] std::filesystem::path choose_settings_folder(
    SDL_Window* window,
    bool needs_player,
    std::string& problem,
    Desktop desktop,
    UserFolder user_folder,
    Locate locate
) {
    // The menu draws its own pointer. Restore it even if the chooser fails.
    struct Cursor {
        bool restore{!SDL_CursorVisible() && SDL_ShowCursor()};

        ~Cursor() {
            if (restore)
                (void)SDL_HideCursor();
        }
    } cursor;

    std::filesystem::path picked;
    if (desktop(picked, problem) || !window)
        return picked;
    problem.clear();
    const auto player = user_folder();
    if (needs_player && player.empty())
        return {};
    return locate(player);
}

} // namespace oa::app
