// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whether a run's environment says nobody watches it: CI, or a video driver
// that shows no window.
#pragma once

#include <algorithm>
#include <string_view>

namespace oa::app {

/// Tests whether nobody can answer a dialog.
///
/// SDL's dialogs ignore the video driver.
///
/// @param ci value of the CI environment variable
/// @param video_drivers SDL video driver hint, a comma-separated list
/// @return true for CI and for a driver list headed by dummy or offscreen
[[nodiscard]] inline bool
unattended_environment(std::string_view ci, std::string_view video_drivers) {
    if (!ci.empty())
        return true;
    const std::string_view first = video_drivers.substr(0, video_drivers.find(','));
    const auto named = [first](std::string_view driver) {
        return std::ranges::equal(first, driver, {}, [](char letter) {
            return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
        });
    };
    return named("dummy") || named("offscreen");
}

} // namespace oa::app
