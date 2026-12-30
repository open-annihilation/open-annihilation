// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's focus ring and hold ring, painted into the frame with the kit.

#include "match_setup.hpp"

#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/keys.hpp"
#include "oa/ui/kit/theme.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>

namespace oa::kingdoms::app::match_calls {
namespace {

/// Widens one 5-bit channel the way a 1-5-5-5 sample is shown.
constexpr uint8_t widen_five(uint32_t five) noexcept {
    return static_cast<uint8_t>((five << 3) | (five >> 2));
}

/// Reads one frame sample as red, green and blue. Bit 15 is not a colour.
void unpack_1555(uint16_t sample, uint8_t& red, uint8_t& green, uint8_t& blue) noexcept {
    red = widen_five((sample >> 10) & 0x1f);
    green = widen_five((sample >> 5) & 0x1f);
    blue = widen_five(sample & 0x1f);
}

/// Packs red, green and blue as a 1-5-5-5 sample, keeping the sample's top bit.
uint16_t pack_1555(uint8_t red, uint8_t green, uint8_t blue, uint16_t previous) noexcept {
    const uint16_t colour = static_cast<uint16_t>(
        ((static_cast<uint16_t>(red >> 3) & 0x1f) << 10) |
        ((static_cast<uint16_t>(green >> 3) & 0x1f) << 5) | (blue >> 3)
    );
    return static_cast<uint16_t>((previous & 0x8000) | colour);
}

/// Copies a rectangle of the frame into a kit surface, draws, and copies it back.
template <typename Draw>
void paint_region(
    present::surface::Frame& frame, int left, int top, int width, int height, Draw draw
) {
    if (width <= 0 || height <= 0 || frame.width() <= 0 || frame.height() <= 0)
        return;
    const int right_edge = std::min(left + width, frame.width());
    const int bottom_edge = std::min(top + height, frame.height());
    left = std::max(left, 0);
    top = std::max(top, 0);
    width = right_edge - left;
    height = bottom_edge - top;
    if (width <= 0 || height <= 0)
        return;

    oa::ui::frontend_renderer::Surface surface;
    surface.width = static_cast<uint32_t>(width);
    surface.height = static_cast<uint32_t>(height);
    surface.rgb.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3);
    uint16_t* pixels = frame.pixels();
    const int stride = frame.stride();
    for (int row = 0; row < height; ++row) {
        const uint16_t* from = pixels + static_cast<std::ptrdiff_t>(top + row) * stride + left;
        uint8_t* to = surface.rgb.data() + static_cast<std::size_t>(row * width) * 3;
        for (int column = 0; column < width; ++column, to += 3)
            unpack_1555(from[column], to[0], to[1], to[2]);
    }

    oa::ui::kit::Canvas canvas;
    canvas.surface = &surface;
    canvas.tones = &oa::ui::kit::olive_tones;
    canvas.placement.scale = 1;
    canvas.placement.clip = {0, 0, width, height};
    draw(canvas, left, top);

    for (int row = 0; row < height; ++row) {
        uint16_t* into = pixels + static_cast<std::ptrdiff_t>(top + row) * stride + left;
        const uint8_t* from = surface.rgb.data() + static_cast<std::size_t>(row * width) * 3;
        for (int column = 0; column < width; ++column, from += 3)
            into[column] = pack_1555(from[0], from[1], from[2], into[column]);
    }
}

} // namespace

void draw_access_rings(Setup& setup) {
    if (!setup.software || setup.report == nullptr)
        return;
    auto& frame = setup.software->frame;
    const auto stop = setup.battle_keys.focused_stop();
    static std::string focused;
    // An idle battle has no focus. Naming that on every picture would change
    // the lines a recorded battle already prints. The line is written only
    // while a button holds the focus. The report is emptied after the panels
    // are drawn, so the same line also goes to the running game's output.
    if (!stop) {
        focused.clear();
    } else {
        std::string line = "HUD focus " + stop->panel + " " + stop->name + " " +
                           std::to_string(stop->x) + "," + std::to_string(stop->y) + " " +
                           std::to_string(stop->width) + "x" + std::to_string(stop->height);
        if (line != focused) {
            *setup.report << line << '\n';
            std::cout << line << '\n' << std::flush;
            focused = std::move(line);
        }
        // The ring sits just outside the button. The button's rectangle is
        // already in the frame's pixels, which is the panel's scale.
        constexpr int margin = 4;
        paint_region(
            frame,
            stop->x - margin,
            stop->y - margin,
            stop->width + margin * 2,
            stop->height + margin * 2,
            [&](oa::ui::kit::Canvas& canvas, int left, int top) {
                oa::ui::kit::draw_focus_ring(
                    canvas, {stop->x - left, stop->y - top, stop->width, stop->height}, true
                );
            }
        );
    }

    const HoldMark mark = setup.battle_keys.hold_mark();
    static int hold_bucket = -1;
    if (!mark.show) {
        hold_bucket = -1;
        return;
    }
    const int bucket = mark.done / 50;
    if (bucket != hold_bucket) {
        *setup.report << "Hold ring " << mark.done << "/1000\n";
        std::cout << "Hold ring " << mark.done << "/1000\n" << std::flush;
        hold_bucket = bucket;
    }
    const int enlarged = std::max(1, frame.width() / 640);
    const int side = 24 * enlarged;
    int centre_x = static_cast<int>(setup.game.mouse_x);
    int centre_y = static_cast<int>(setup.game.mouse_y);
    if (centre_x == 0 && centre_y == 0) {
        centre_x = frame.width() / 2;
        centre_y = frame.height() / 2;
    }
    oa::ui::kit::HoldRingLook look;
    look.done = mark.done;
    look.whole = 1000;
    look.reduced_motion = mark.reduced_motion;
    paint_region(
        frame,
        centre_x - side / 2,
        centre_y - side / 2,
        side,
        side,
        [&](oa::ui::kit::Canvas& canvas, int left, int top) {
            (void)oa::ui::kit::draw_centred_hold_ring(
                canvas, centre_x - left, centre_y - top, side, look
            );
        }
    );
}

} // namespace oa::kingdoms::app::match_calls
