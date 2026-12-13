// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit declares no routine. It publishes the device format, the startup
// wave and the view levels.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/test/check.hpp"

int main() {
    using namespace oa::kingdoms::audio::sound;
    OA_CHECK(not_implemented_playback().empty());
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
    return oa::test::check_exit_status();
}
