// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// audio_report_init_failure and audio_play_positional have no body yet.
// The published values and placed_level are checked here, once each.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/test/check.hpp"

int main() {
    using namespace oa::kingdoms::audio::sound;
    const std::span<const std::string_view> names = not_implemented_playback();
    OA_CHECK(names.size() == 2);
    OA_CHECK(names[0] == "audio_report_init_failure");
    OA_CHECK(names[1] == "audio_play_positional");
    OA_CHECK(device_sample_rate == 22050);
    OA_CHECK(device_bits == 16);
    OA_CHECK(device_channels == 2);
    OA_CHECK(startup_wave == "sounds\\menubutton.wav");
    OA_CHECK(startup_pause_ms == 200);
    OA_CHECK(startup_volume == 0);
    OA_CHECK(startup_priority == 0);
    OA_CHECK(startup_pan == 0);
    OA_CHECK(startup_flag == 0);
    OA_CHECK(volume_in_view == 127);
    OA_CHECK(volume_outside_view == 64);
    OA_CHECK(pan_min == 0);
    OA_CHECK(pan_max == 127);

    const PlacedLevel left = placed_level(100, 200, 100, 200, 40, 30);
    OA_CHECK(left.volume == volume_in_view);
    OA_CHECK(left.pan == 32);
    const PlacedLevel center = placed_level(132, 50, 100, 50, 5, 8);
    OA_CHECK(center.volume == volume_in_view);
    OA_CHECK(center.pan == 64);
    const PlacedLevel right = placed_level(740, 200, 100, 200, 40, 30);
    OA_CHECK(right.volume == volume_in_view);
    OA_CHECK(right.pan == 96);
    const PlacedLevel past_right = placed_level(741, 200, 100, 200, 40, 30);
    OA_CHECK(past_right.volume == volume_outside_view);
    OA_CHECK(past_right.pan == 96);
    const PlacedLevel above = placed_level(100, 199, 100, 200, 40, 30);
    OA_CHECK(above.volume == volume_outside_view);
    OA_CHECK(above.pan == 32);
    const PlacedLevel high = placed_level(96, 0, 0, 0, 4, 4);
    OA_CHECK(high.volume == volume_outside_view);
    OA_CHECK(high.pan == pan_max);
    const PlacedLevel low = placed_level(-33, 0, 0, 0, 4, 4);
    OA_CHECK(low.volume == volume_outside_view);
    OA_CHECK(low.pan == pan_min);
    const PlacedLevel toward_zero = placed_level(-1, 0, 0, 0, 5, 1);
    OA_CHECK(toward_zero.volume == volume_outside_view);
    OA_CHECK(toward_zero.pan == 38);
    return oa::test::check_exit_status();
}
