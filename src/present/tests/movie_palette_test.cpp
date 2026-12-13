// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Palette size, reserved colours and the clear colour of this game's movie.

#include "oa/present/movie_surface.hpp"

#include <cstdint>
#include <cstdio>

namespace {

int failures = 0;

void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

} // namespace

int main() {
    oa::Palette system{};
    for (int32_t i = 0; i < 256; ++i) {
        system.entries[i].flags = 0x7f;
        system.entries[i].r = static_cast<uint8_t>(i);
    }
    oa::present::movie::MoviePlayback playback;
    oa::present::movie::read_system_palette(playback, system);
    check(
        playback.palette.entries[0].flags == 0 && playback.palette.entries[9].flags == 0 &&
            playback.palette.entries[10].flags == 0x04 &&
            playback.palette.entries[245].flags == 0x04 &&
            playback.palette.entries[246].flags == 0 && playback.palette.entries[255].flags == 0 &&
            playback.palette.entries[255].r == 255,
        "ten colours at each end of the 256-colour palette stay reserved"
    );

    uint8_t rgb[256 * 3]{};
    rgb[255 * 3] = 40;
    rgb[255 * 3 + 1] = 41;
    rgb[255 * 3 + 2] = 42;
    oa::present::movie::copy_frame_palette(playback, rgb);
    check(
        playback.palette.entries[255].r == 40 && playback.palette.entries[255].g == 41 &&
            playback.palette.entries[255].b == 42,
        "the frame palette copies all 256 colours"
    );

    uint8_t pixels[8]{};
    pixels[0] = 9;
    oa::Surface surface{};
    surface.pixels = pixels;
    surface.pitch = 4;
    surface.height = 2;
    surface.width = 4;
    oa::present::movie::clear_movie_surface(&surface);
    check(pixels[0] == 0 && pixels[4] == 0, "the movie surface clears to colour 0");

    if (failures != 0) {
        return 1;
    }
    std::puts("movie palette tests passed");
    return 0;
}
