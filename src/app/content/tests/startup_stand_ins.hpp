// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the game's own program supplies to the startup windows library, for a
// test program that links the library without it. A test program includes
// this in one source file.
#pragma once

#include "folder_chooser_screen.hpp"
#include "oa/app/app.hpp"
#include "oa/test/check.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace oa::app {

/// The test has no launch pump to release.
void release_launch_window() {
}

/// A picker must go through the platform hooks, never a system dialog.
FolderPick pick_folder_with_dialog(
    const fs::path&, std::string_view, fs::path*, std::string*, SDL_Window*, bool
) {
    OA_CHECK(false);
    return FolderPick::unavailable;
}

/// What the locator in the game's window answers when it is asked for a place to copy from.
/// Without one it stays closed.
inline fs::path (*answer_copy_place)(const CopyPlaceAsk& ask) = nullptr;

/// Answers with that, in place of the locator.
fs::path run_copy_place_chooser(const Options&, SDL_Window*, const CopyPlaceAsk& ask) {
    OA_CHECK(answer_copy_place != nullptr);
    return answer_copy_place != nullptr ? answer_copy_place(ask) : fs::path{};
}

/// The locator in the game's window stays closed while a picker answers.
bool run_folder_chooser_until_resolved(
    const Options&,
    const FolderChooserDisplayHooks&,
    GameFilesNeeded&,
    std::optional<GameDirectory>&
) {
    OA_CHECK(false);
    return false;
}

} // namespace oa::app
