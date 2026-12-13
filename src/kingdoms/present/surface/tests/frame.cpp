// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The 16-bit picture a Kingdoms frame is drawn into.

#include "oa/kingdoms/present/surface.hpp"

#include "oa/test/check.hpp"

int main() {
    oa::kingdoms::present::surface::Frame frame(4, 2);
    OA_CHECK(frame.width() == 4);
    OA_CHECK(frame.height() == 2);
    OA_CHECK(frame.stride() == 4);
    OA_CHECK(frame.pixel_count() == 8);
    OA_CHECK(frame.clip_left() == 0);
    OA_CHECK(frame.clip_top() == 0);
    OA_CHECK(frame.clip_right() == 4);
    OA_CHECK(frame.clip_bottom() == 2);
    OA_CHECK(frame.pixels()[0] == 0);
    OA_CHECK(frame.pixels()[7] == 0);

    frame.set_clip(2, 3, 9, 8);
    OA_CHECK(frame.clip_left() == 2);
    OA_CHECK(frame.clip_top() == 3);
    OA_CHECK(frame.clip_right() == 9);
    OA_CHECK(frame.clip_bottom() == 8);

    frame.fill(0x00ffffff);
    for (int i = 0; i < frame.pixel_count(); ++i) {
        OA_CHECK(frame.pixels()[i] == 0xffff);
    }

    oa::kingdoms::present::surface::Frame channels(1, 4, 1);
    channels.pixels()[0] = 1;
    channels.pixels()[1] = 1;
    channels.pixels()[2] = 1;
    channels.pixels()[3] = 1;
    channels.fill(0x00ff0000);
    OA_CHECK(channels.pixels()[0] == 0xf800);
    OA_CHECK(channels.pixels()[3] == 0xf800);
    channels.fill(0x0000ff00);
    OA_CHECK(channels.pixels()[0] == 0x07e0);
    channels.fill(0x000000ff);
    OA_CHECK(channels.pixels()[0] == 0x001f);
    channels.fill(0x00ff0080);
    OA_CHECK(channels.pixels()[0] == 0xf810);

    oa::kingdoms::present::surface::Frame tail(5, 1, 5);
    for (int i = 0; i < tail.pixel_count(); ++i) {
        tail.pixels()[i] = uint16_t((i * 3 + 1) & 0xffff);
    }
    tail.fill(0x00ff0000);
    OA_CHECK(tail.pixels()[0] == 0xf800);
    OA_CHECK(tail.pixels()[1] == 0xf800);
    OA_CHECK(tail.pixels()[2] == 0xf800);
    OA_CHECK(tail.pixels()[3] == 0xf800);
    OA_CHECK(tail.pixels()[4] == 0x000d);

    oa::kingdoms::present::surface::Frame odd(3, 3, 3);
    for (int i = 0; i < odd.pixel_count(); ++i) {
        odd.pixels()[i] = uint16_t((i * 3 + 1) & 0xffff);
    }
    odd.fill(0x0000ff80);
    for (int i = 0; i < 8; ++i) {
        OA_CHECK(odd.pixels()[i] == 0x07f0);
    }
    OA_CHECK(odd.pixels()[8] == 0x0019);

    oa::kingdoms::present::surface::Frame pitched(2, 2, 4);
    OA_CHECK(pitched.stride() == 4);
    OA_CHECK(pitched.pixel_count() == 8);
    pitched.fill(0x00000000);
    for (int i = 0; i < pitched.pixel_count(); ++i) {
        OA_CHECK(pitched.pixels()[i] == 0);
    }

    oa::kingdoms::present::surface::Frame blank(0, 0);
    OA_CHECK(blank.pixel_count() == 0);
    blank.fill(0x00ffffff);

    return oa::test::check_exit_status();
}
