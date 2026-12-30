// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each game's row names the colours OA's screens are drawn in: a canvas that
// is handed them draws the game's own accent. A canvas handed none draws in
// greys.
#include "oa/app/startup/game_locate.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/canvas.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace {

namespace kit = oa::ui::kit;

using Accent = std::vector<uint8_t>;

/// Draws a pixel of a canvas's accent.
///
/// @param tones the colours the canvas is handed; null leaves it as it is made
/// @return the pixel's red, green and blue
Accent drawn_accent(const kit::Tones* tones) {
    oa::ui::frontend_renderer::Surface surface{.width = 1, .height = 1, .rgb = {0, 0, 0}};
    kit::Canvas canvas;
    canvas.surface = &surface;
    canvas.placement.scale = 1;
    if (tones != nullptr)
        canvas.tones = tones;
    kit::fill_rect(canvas, {0, 0, 1, 1}, kit::colour::accent);
    return surface.rgb;
}

} // namespace

int main() {
    using oa::app::GameId;
    OA_CHECK(drawn_accent(oa::app::game_row(GameId::totala).tones) == (Accent{0x9c, 0xcc, 0x3c}));
    OA_CHECK(drawn_accent(oa::app::game_row(GameId::kingdoms).tones) == (Accent{0x59, 0x34, 0x11}));
    OA_CHECK(drawn_accent(nullptr) == (Accent{0xe7, 0xe4, 0xc3}));
    return oa::test::check_exit_status();
}
