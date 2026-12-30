// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drives the installed game in a window of its first size, whatever the player's own is.
#pragma once

#include "menu_play.hpp"

#include "oa/test/scratch_directory.hpp"

#include <filesystem>
#include <system_error>

namespace oa::kingdoms::app {

/// A game in a window that keeps its preferences in a folder of the test's own. The player's
/// own preferences hold a size and a place for the window, which move what a press lands on.
struct WindowedPlay : MenuPlay {
    std::filesystem::path home{oa::test::make_scratch_directory("kingdoms-windowed-play")};

    /// Names the installed game and the test's preferences; nothing is opened yet.
    WindowedPlay() {
        run.headless = false;
        run.preferences_file = home / "preferences.conf";
    }

    WindowedPlay(const WindowedPlay&) = delete;
    WindowedPlay& operator=(const WindowedPlay&) = delete;

    /// Removes the test's preferences.
    ~WindowedPlay() {
        std::error_code ignored;
        std::filesystem::remove_all(home, ignored);
    }
};

} // namespace oa::kingdoms::app
