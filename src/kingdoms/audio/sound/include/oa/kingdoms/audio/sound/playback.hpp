// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Device format, startup wave and view level for Kingdoms sound.
// audio_report_init_failure and audio_play_positional have no body yet.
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

/// Volume and pan for one sound at whole map coordinates.
struct PlacedLevel {
    int32_t volume{};
    int32_t pan{};
};

/// Volume and pan of a sound against the view.
///
/// The sound is inside when view_x <= x <= view_x + 16 * width and
/// view_y <= z <= view_y + 16 * height. Inside uses volume_in_view and
/// outside uses volume_outside_view. Pan is
/// ((x - 16 * (width / 2) - view_x) * 64) / (16 * width) + 64, then clamped
/// to pan_min..pan_max. width is halved before it is scaled. width is not zero.
///
/// @param x map x of the sound
/// @param z map z of the sound
/// @param view_x left of the view
/// @param view_y top of the view
/// @param width view width in cells
/// @param height view height in cells
/// @return the volume and the pan
constexpr PlacedLevel placed_level(
    int32_t x, int32_t z, int32_t view_x, int32_t view_y, int32_t width, int32_t height
) noexcept {
    const bool inside =
        view_x <= x && x <= view_x + 16 * width && view_y <= z && z <= view_y + 16 * height;
    int32_t pan = ((x - 16 * (width / 2) - view_x) * 64) / (16 * width) + 64;
    if (pan < pan_min)
        pan = pan_min;
    else if (pan > pan_max)
        pan = pan_max;
    return PlacedLevel{inside ? volume_in_view : volume_outside_view, pan};
}

/// Names the routines of this unit that have no body yet.
///
/// @return audio_report_init_failure, then audio_play_positional
[[nodiscard]] std::span<const std::string_view> not_implemented_playback() noexcept;

} // namespace oa::kingdoms::audio::sound
