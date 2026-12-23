// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The presenter's character drawing: its own font layout, and no rows when
// the height byte is zero.
#include "oa/present/raster.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>

int main() {
    const uint8_t font[] = {2, 0, 0, 'A', 6, 0, 3, 0xA8, 0x00};
    uint8_t pixels[8 * 4]{};
    oa::present::draw_font_text(pixels, 8, font, "A", 1, 1, 9, 2, 0);
    OA_CHECK(pixels[1 * 8 + 1] == 9);
    OA_CHECK(pixels[1 * 8 + 2] == 2);
    OA_CHECK(pixels[1 * 8 + 3] == 9);
    OA_CHECK(pixels[2 * 8 + 1] == 2);
    OA_CHECK(pixels[2 * 8 + 2] == 9);

    // The byte after the height is 2. A height read from there would draw,
    // and so would any row asked for a height of zero.
    const uint8_t flat[] = {0, 2, 0, 'A', 6, 0, 3, 0xFF, 0x00};
    uint8_t blank[8 * 4];
    std::memset(blank, 0x5A, sizeof(blank));
    oa::present::draw_font_text(blank, 8, flat, "A", 0, 0, 9, 2, 0);
    for (const uint8_t pixel : blank) {
        OA_CHECK(pixel == 0x5A);
    }
    return oa::test::check_exit_status();
}
