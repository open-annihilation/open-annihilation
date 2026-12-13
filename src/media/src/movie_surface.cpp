// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/media/movie_surface.hpp"

#include <cstdint>

namespace oa::media::playback {

namespace {

bool masks_are(uint32_t r, uint32_t g, uint32_t b, uint32_t er, uint32_t eg, uint32_t eb) noexcept {
    return r == er && g == eg && b == eb;
}

} // namespace

uint32_t movie_pixel_format(
    int32_t bits, uint32_t red_mask, uint32_t green_mask, uint32_t blue_mask
) noexcept {
    if (bits == 8) {
        return movie_format_8bit;
    }
    if (masks_are(red_mask, green_mask, blue_mask, 0xF800, 0x07E0, 0x001F)) {
        return movie_format_rgb565;
    }
    if (masks_are(red_mask, green_mask, blue_mask, 0xF800, 0x07C0, 0x003F)) {
        return movie_format_bgr565;
    }
    if (masks_are(red_mask, green_mask, blue_mask, 0x7C00, 0x03E0, 0x001F)) {
        return movie_format_rgb555;
    }
    if (masks_are(red_mask, green_mask, blue_mask, 0xFC00, 0x03E0, 0x001F)) {
        return movie_format_rgb655;
    }
    return 0;
}

} // namespace oa::media::playback
