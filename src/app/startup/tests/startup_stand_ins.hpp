// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the game's own program supplies to the startup windows library, for a
// test program that links the library without it. A test program includes
// this in one source file.
#pragma once

#include "oa/app/startup/folder_chooser_screen.hpp"
#include "oa/app/startup/game_directory_dialog.hpp"
#include "oa/app/shell/start_options.hpp"
#include "oa/test/check.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace oa::app {

/// A picker must go through the platform hooks, never a system dialog.
FolderPick pick_folder_with_dialog(
    const fs::path&, std::string_view, fs::path*, std::string*, SDL_Window*, bool
) {
    OA_CHECK(false);
    return FolderPick::unavailable;
}

/// What the locator in the game's window answers when it is asked for a place of a game.
/// Without one it stays closed.
inline fs::path (*answer_place)(const PlaceAsk& ask) = nullptr;

/// Answers with that, in place of the locator.
fs::path run_place_chooser(const StartOptions&, SDL_Window*, const PlaceAsk& ask) {
    OA_CHECK(answer_place != nullptr);
    return answer_place != nullptr ? answer_place(ask) : fs::path{};
}

/// The locator in the game's window stays closed while a picker answers.
bool run_folder_chooser_until_resolved(
    const StartOptions&,
    const FolderChooserDisplayHooks&,
    GameFilesNeeded&,
    std::optional<GameDirectory>&
) {
    OA_CHECK(false);
    return false;
}

} // namespace oa::app
