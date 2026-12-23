// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the tests of the game's window share: a preferences file in a scratch
// folder, a start with nothing stored, and a window of SDL's dummy video
// driver, whose display is 1024x768.
#pragma once

#include "oa/app/shell/screen_size.hpp"

#include "oa/platform/preferences.hpp"
#include "oa/test/scratch_directory.hpp"

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>

namespace oa::app::window_fixtures {

using Window = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;

/// A preferences file in a scratch folder of its own, removed at the end.
struct Profile {
    std::filesystem::path folder{oa::test::make_scratch_directory("oa-window-start")};
    std::filesystem::path file{folder / "preferences.json"};

    /// Removes the folder and the file in it.
    ~Profile() {
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
    }

    /// Stores a window's place in the file.
    ///
    /// @param text the place's text
    void store(const char* text) const {
        oa::platform::preferences::save(file, {{std::string(window_place_key), text}});
    }

    /// Returns the place's text in the file.
    ///
    /// @return the text; nothing without the key
    std::optional<std::string> stored() const {
        const auto values = oa::platform::preferences::load(file);
        const auto found = values.find(std::string(window_place_key));
        if (found == values.end())
            return std::nullopt;
        return found->second;
    }
};

/// Returns a start with a 640x480 window of the game's own and nothing
/// stored.
///
/// @param profile the preferences file
/// @return the request
inline WindowStartRequest plain_start(const Profile& profile) {
    WindowStartRequest request;
    request.preferences = profile.file;
    request.fallback = {640, 480};
    return request;
}

/// Opens a window of a size on the dummy driver.
///
/// @param width the contents' width
/// @param height the contents' height
/// @return the window
inline Window open_window(int width, int height) {
    return {
        create_game_window("test", width, height, SDL_WINDOW_RESIZABLE, 40, 30), SDL_DestroyWindow
    };
}

} // namespace oa::app::window_fixtures
