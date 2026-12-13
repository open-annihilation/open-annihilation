// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Device format, startup wave and view levels. This unit declares no routine.

#include "oa/kingdoms/audio/sound.hpp"

namespace oa::kingdoms::audio::sound {
namespace {

static_assert(device_sample_rate == 22050);
static_assert(device_bits == 16);
static_assert(device_channels == 2);
static_assert(startup_pause_ms == 200);
static_assert(startup_volume == 0);
static_assert(startup_priority == 0);
static_assert(startup_pan == 0);
static_assert(startup_flag == 0);
static_assert(volume_in_view == 127);
static_assert(volume_outside_view == 64);
static_assert(pan_min == 0);
static_assert(pan_max == 127);
static_assert(pan_min < pan_max);
static_assert(volume_outside_view < volume_in_view);

} // namespace

std::span<const std::string_view> not_implemented_playback() noexcept {
    return {};
}

} // namespace oa::kingdoms::audio::sound
