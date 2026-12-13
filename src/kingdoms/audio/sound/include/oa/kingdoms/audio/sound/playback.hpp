// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Device format, startup wave and view levels for Kingdoms sound.
// This unit declares no routine.
#pragma once

#include <stdint.h>

#include <span>
#include <string_view>

namespace oa::kingdoms::audio::sound {

/// Sample rate, in hertz, passed when the device opens.
inline constexpr uint32_t device_sample_rate = 22050;

/// Bits per sample passed when the device opens.
inline constexpr uint16_t device_bits = 16;

/// Channel count passed when the device opens.
inline constexpr uint16_t device_channels = 2;

/// Wave played once after the device opens, then stopped.
inline constexpr std::string_view startup_wave = "sounds\\menubutton.wav";

/// How long that wave is left playing, in milliseconds.
inline constexpr uint32_t startup_pause_ms = 200;

/// Volume of the startup wave.
inline constexpr int32_t startup_volume = 0;

/// Priority of the startup wave.
inline constexpr int32_t startup_priority = 0;

/// Pan of the startup wave.
inline constexpr int32_t startup_pan = 0;

/// Flag passed with the startup wave.
inline constexpr uint8_t startup_flag = 0;

/// Volume used when the sound's position is inside the view.
inline constexpr int32_t volume_in_view = 127;

/// Volume used when the sound's position is outside the view.
inline constexpr int32_t volume_outside_view = 64;

/// Lowest pan passed with those volumes.
inline constexpr int32_t pan_min = 0;

/// Highest pan passed with those volumes.
inline constexpr int32_t pan_max = 127;

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_playback() noexcept;

} // namespace oa::kingdoms::audio::sound
