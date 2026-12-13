// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms sound. Playback names audio_report_init_failure and
// audio_play_positional, which have no body yet, and publishes the device
// format, the startup wave and the view level.
#pragma once

#include "oa/kingdoms/audio/sound/order_steps.hpp"
#include "oa/kingdoms/audio/sound/playback.hpp"

#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::audio::sound {

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] inline void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::audio::sound
