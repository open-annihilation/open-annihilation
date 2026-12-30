// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/player_folder.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/package_install.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/base/threads.hpp"
#include "oa/platform/preferences.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>

namespace oa::app {

namespace fs = std::filesystem;

namespace {

/// The slices a wait between renames pumps SDL's events in, in milliseconds.
constexpr uint32_t kWaitSliceMs = 50;

/// Waits between tries of a rename while the window shows, keeping it
/// answering: SDL's events are pumped every slice.
///
/// @param milliseconds how long
void wait_pumping(void*, uint32_t milliseconds) {
    while (milliseconds > 0) {
        const uint32_t slice = std::min(milliseconds, kWaitSliceMs);
        SDL_PumpEvents();
        oa::base::threads::sleep_ms(slice);
        milliseconds -= slice;
    }
}

} // namespace

std::optional<fs::path> player_folder(const StartOptions& options) {
    try {
        const fs::path preferences = preference_file(options.preferences_file);
        std::error_code failure;
        oa::platform::preferences::Values values;
        if (fs::exists(preferences, failure) && !failure)
            values = oa::platform::preferences::load(preferences);
        std::string note;
        return own_user_folder(
            options.user_folder, options.preferences_file, preferences, values, note
        );
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

void recover_package_installs(const StartOptions& options) {
    try {
        const fs::path preferences = preference_file(options.preferences_file);
        std::error_code error;
        const oa::platform::preferences::Values values =
            fs::exists(preferences, error) ? oa::platform::preferences::load(preferences)
                                           : oa::platform::preferences::Values{};
        std::string note;
        const fs::path folder = own_user_folder(
            options.user_folder, options.preferences_file, preferences, values, note
        );
        for (const package_install::PackageKind& kind : package_install::package_kinds()) {
            const auto recovery =
                package_install::recover_changes(kind, folder / std::string(kind.root_folder));
            package_install::keep_discards(recovery.discards);
        }
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: package install: nothing settled: " << error.what()
                  << '\n';
    }
}

void finish_package_changes() {
    package_install::ChangeOptions change{};
    change.hooks.wait = wait_pumping;
    package_install::finish_pending_change(change);
}

} // namespace oa::app
