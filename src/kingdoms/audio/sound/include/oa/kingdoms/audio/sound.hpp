// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms sound. Playback opens the device, plays a sound at a map position,
// and publishes the device format, the startup wave and the view level.
#pragma once

#include "oa/kingdoms/audio/sound/channels.hpp"
#include "oa/kingdoms/audio/sound/order_steps.hpp"
#include "oa/kingdoms/audio/sound/playback.hpp"
#include "oa/kingdoms/audio/sound/world.hpp"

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
