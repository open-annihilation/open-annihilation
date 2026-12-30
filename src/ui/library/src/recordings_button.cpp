// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/library/recordings_button.hpp"

#include "oa/ui/kit/components.hpp"

namespace oa::ui::library {

paint::Canvas draw_recordings_button(kit::OaButtonState state) {
    using kit::Colour;
    using kit::fill_corner_rect;
    using kit::fill_rect;
    using kit::outline_corner_rect;
    auto pixels = paint::make_canvas(recordings_button_side, recordings_button_side);
    paint::Painter painter(pixels);
    kit::Canvas c;
    c.smooth.painter = &painter;
    const Colour gold = state == kit::OaButtonState::pressed   ? Colour{150, 112, 40}
                        : state == kit::OaButtonState::hovered ? Colour{255, 223, 115}
                                                               : Colour{214, 172, 66};
    constexpr Colour shadow{49, 30, 15}, paper{241, 212, 152}, ink{73, 43, 14};
    fill_corner_rect(c, {0, 0, 54, 54}, 27, shadow);
    fill_corner_rect(c, {1, 1, 52, 52}, 26, gold);
    fill_corner_rect(c, {3, 3, 48, 48}, 24, {122, 72, 26});
    outline_corner_rect(c, {4, 4, 46, 46}, 23, paper);
    fill_corner_rect(c, {6, 6, 42, 42}, 21, shadow);
    fill_rect(c, {16, 15, 22, 24}, paper);
    for (int y : {12, 36}) {
        fill_corner_rect(c, {13, y, 28, 6}, 3, gold);
        outline_corner_rect(c, {13, y, 28, 6}, 3, ink);
        fill_rect(c, {16, y + 1, 22, 1}, paper);
    }
    for (int x = -10; x <= 10; ++x) {
        const int half = 6 - (x * x + 10) / 20;
        fill_rect(c, {27 + x, 27 - half, 1, half * 2 + 1}, ink);
    }
    fill_corner_rect(c, {22, 22, 10, 10}, 5, gold);
    fill_corner_rect(c, {24, 24, 6, 6}, 3, shadow);
    fill_rect(c, {27, 24, 2, 2}, paper);
    return pixels;
}

} // namespace oa::ui::library
