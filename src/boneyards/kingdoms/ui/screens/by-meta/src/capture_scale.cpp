// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The scale of a contested territory: Honor's green against Terror's brown.
#include "capture_scale.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>

namespace oa::boneyards::kingdoms_ui_screens_by_meta {
namespace {

using kingdoms_crusades::ColourPicture;
using kingdoms_crusades::IndexedPicture;
using kingdoms_crusades::picture_colour16;
using kingdoms_crusades::Territory;

/// The colours of the frame: its outer edge, and the ring inside it, which
/// is also the border between the sides.
constexpr uint16_t kEdge = 0xb148;
constexpr uint16_t kBlack = 0x8000;
/// Pixels of the frame at each side of the scale that the flames leave alone.
constexpr int32_t kFramePixels = 3;
/// The strongest activity the colours show.
constexpr int32_t kMostActivity = 6;
/// The mask's colour that leaves the flame as it is, only darker.
constexpr uint8_t kClearMask = 0xf6;

/// Red, green and blue, each 0 to 255.
using Channels = std::array<double, 3>;
constexpr Channels kHonorColour{113, 132, 84};
constexpr Channels kTerrorColour{136, 85, 63};

/// Returns how far a pixel lies on Honor's part (above 0) or on Terror's
/// (below 0) of the border between them, which leans the way the side ahead pushes.
int32_t from_border(
    const Territory& territory, int32_t width, int32_t height, int32_t x, int32_t y
) noexcept {
    constexpr int32_t honor = 1, terror = 2;
    const int32_t half = height / 2;
    const auto border = static_cast<int32_t>(
        static_cast<double>(width - height) * territory.activity_scale + half - x
    );
    const int32_t lean = half - std::abs(y - half);
    if (territory.activity_side == honor)
        return border + lean;
    return territory.activity_side == terror ? border - lean : border;
}

/// Returns a side's colour, the brighter the stronger the activity.
uint16_t side_colour(const Territory& territory, const Channels& colour) noexcept {
    const int32_t strength = std::clamp(territory.activity_count, 0, kMostActivity);
    const double part = static_cast<double>(strength) * 0.16666667F * 0.3F + 0.63F;
    const auto channel = [&](std::size_t at) { return static_cast<uint8_t>(part * colour[at]); };
    return picture_colour16(channel(0), channel(1), channel(2));
}

/// Returns a colour's channels.
Channels channels(uint16_t colour) noexcept {
    const auto channel = [&](int shift) {
        return static_cast<double>((colour >> shift & 0x1f) * 8);
    };
    return {channel(10), channel(5), channel(0)};
}

std::size_t place(const ColourPicture& picture, int32_t x, int32_t y) noexcept {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(picture.width) +
           static_cast<std::size_t>(x);
}

} // namespace

CaptureScale scale_picture(const Territory& territory, int32_t width, int32_t height) {
    const uint16_t honor = side_colour(territory, kHonorColour);
    const uint16_t terror = side_colour(territory, kTerrorColour);
    CaptureScale made;
    made.flame.width = width;
    made.flame.height = height;
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) {
            const int32_t depth = std::min({x, y, width - 1 - x, height - 1 - y});
            const int32_t side = from_border(territory, width, height, x, y);
            uint16_t colour = side > 0 ? honor : side < 0 ? terror : kBlack;
            if (depth == 0)
                colour = kEdge;
            else if (depth == 1)
                colour = kBlack;
            made.flame.pixels.push_back(colour);
        }
    made.shown = made.flame;
    return made;
}

void burn_scale(
    CaptureScale& scale,
    const Territory& territory,
    const IndexedPicture& mask,
    DrawNumber draw,
    void* user
) {
    ColourPicture& flame = scale.flame;
    const uint16_t honor = side_colour(territory, kHonorColour);
    const uint16_t terror = side_colour(territory, kTerrorColour);
    const bool masked = mask.width == flame.width && mask.height == flame.height;
    const auto weight = [&](float least) {
        return static_cast<float>(static_cast<double>(draw(user)) * 9.155274e-06F + least);
    };
    for (int32_t y = kFramePixels; y < flame.height - kFramePixels; ++y)
        for (int32_t x = kFramePixels; x < flame.width - kFramePixels; ++x) {
            const int32_t side = from_border(territory, flame.width, flame.height, x, y);
            float weights[5]{};
            for (float& each : weights)
                each = weight(&each == weights ? 0.055F : 0.05F);
            float grain[3]{};
            for (float& each : grain)
                each = static_cast<float>(static_cast<double>(draw(user)) * 9.155273e-07F);

            const std::size_t at = place(flame, x, y);
            const Channels self = channels(flame.pixels[at]);
            // Beside the border a pixel feeds on none of the other side's.
            constexpr int32_t honor_next = 2, terror_next = -1;
            const bool next_to_border = side == honor_next || side == terror_next;
            const auto neighbour = [&](bool kept, std::size_t from) {
                return kept ? self : channels(flame.pixels[from]);
            };
            const std::size_t row = static_cast<std::size_t>(flame.width);
            const Channels up = neighbour(next_to_border, at - row);
            const Channels right = neighbour(side == honor_next, at + 1);
            const Channels left = neighbour(side == terror_next, at - 1);
            const Channels down = neighbour(next_to_border, at + row);

            constexpr double grain_strength = 240;
            uint8_t burnt[3]{};
            for (std::size_t i = 0; i < 3; ++i)
                burnt[i] = static_cast<uint8_t>(std::min(
                    down[i] * weights[4] + left[i] * weights[3] + right[i] * weights[2] +
                        up[i] * weights[1] + self[i] * weights[0] + grain[i] * grain_strength,
                    255.0
                ));
            flame.pixels[at] = picture_colour16(burnt[0], burnt[1], burnt[2]);

            uint16_t colour = kBlack;
            if (side == 1)
                colour = honor;
            else if (side == -1)
                colour = terror;
            else if (side != 0) {
                const uint8_t index = masked ? mask.pixels[at] : kClearMask;
                Channels over{};
                if (index != kClearMask)
                    over = channels(picture_colour16(
                        mask.palette[index][0], mask.palette[index][1], mask.palette[index][2]
                    ));
                const auto mixed = [&](std::size_t i) {
                    return static_cast<uint8_t>(over[i] * 0.35F + burnt[i] * 0.65F);
                };
                colour = picture_colour16(mixed(0), mixed(1), mixed(2));
            }
            scale.shown.pixels[at] = colour;
        }
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_meta
