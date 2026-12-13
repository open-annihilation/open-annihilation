// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Device format, startup wave and view level. audio_report_init_failure and
// audio_play_positional have no body yet.

#include "oa/kingdoms/audio/sound.hpp"

namespace oa::kingdoms::audio::sound {
namespace {

constexpr std::string_view k_pending[] = {
    "audio_report_init_failure", // Reports that the sound device did not open.
    "audio_play_positional",     // Plays one sound at a map position.
};

} // namespace

std::span<const std::string_view> not_implemented_playback() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::audio::sound
