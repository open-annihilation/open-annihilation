// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "renderer_ladder.hpp"

#include "oa/present/scene/terrain_source.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace oa::kingdoms::app {

namespace {

using Pixel = present::scene::BlendMap::Pixel;

/// The levels a pixel at a model may differ by with nothing mixed on it: the
/// card finds a face's edge and its texels by its own arithmetic.
constexpr int32_t mesh_levels = 2;
/// The most pixels at models outside that, of a thousand on the battlefield.
constexpr std::size_t mesh_per_thousand = 5;

/// The largest gap one channel can have, over every colour, by how often it
/// was mixed half and half (0, 1, 2 and so on; the last stands for more).
constexpr std::array<int32_t, 6> no_weight{0, 9, 13, 15, 16, 17};
constexpr std::array<int32_t, 5> one_weight{9, 16, 20, 23, 24};
constexpr std::array<int32_t, 4> two_weights{16, 24, 28, 30};
/// The same for red on the first pixel of a pair under a fading shroud tile,
/// alone and with one other mix by weight.
constexpr std::array<int32_t, 5> pair_red{17, 24, 28, 30, 31};
constexpr std::array<int32_t, 5> pair_red_weighted{24, 31, 35, 37, 38};

template <std::size_t count>
int32_t level(const std::array<int32_t, count>& levels, uint8_t half) noexcept {
    return levels[std::min<std::size_t>(half, count - 1)];
}

/// Takes one 8-bit channel.
constexpr int32_t channel(uint32_t colour, int shift) noexcept {
    return static_cast<int32_t>((colour >> shift) & 0xffU);
}

constexpr int red_shift = 16;
constexpr std::array<int, 3> shifts{red_shift, 8, 0};

/// Tells whether two pixels show the same colour.
constexpr bool same_colour(uint32_t a, uint32_t b) noexcept {
    constexpr uint32_t colour = 0x00ffffffU;
    return ((a ^ b) & colour) == 0;
}

/// Tells whether a pixel lies beside the edge of a square of ground.
constexpr bool on_seam(int32_t map_pixel) noexcept {
    constexpr auto edge = oa::present::scene::terrain_cell_edge;
    const auto at = ((map_pixel % edge) + edge) % edge;
    return at == 0 || at == edge - 1;
}

} // namespace

bool LadderCounts::within() const noexcept {
    constexpr std::size_t thousand = 1000;
    return opaque == 0 && blended == 0 && seams == 0 &&
           mesh * thousand <= field * mesh_per_thousand;
}

std::optional<int32_t> blend_bound(const Pixel& pixel, bool red) noexcept {
    if (red && pixel.pair_first) {
        if (pixel.weighted == 0)
            return level(pair_red, pixel.half);
        if (pixel.weighted == 1)
            return level(pair_red_weighted, pixel.half);
        return std::nullopt;
    }
    switch (pixel.weighted + (pixel.faded_tile ? 1 : 0)) {
    case 0:
        return level(no_weight, pixel.half);
    case 1:
        return level(one_weight, pixel.half);
    case 2:
        if (pixel.half < two_weights.size())
            return two_weights[pixel.half];
        return std::nullopt;
    default:
        return std::nullopt;
    }
}

/// Tells whether a card's pixel is as near Software's as the blends mixed
/// into that pixel allow.
///
/// @param software Software's colour
/// @param card the card's
/// @param pixel what Software mixed into the pixel
/// @param least the levels a channel may differ by whatever was mixed
/// @return true within the bound, in every channel
[[nodiscard]] static bool
within_bound(uint32_t software, uint32_t card, const Pixel& pixel, int32_t least) noexcept {
    return std::ranges::all_of(shifts, [&](int shift) {
        const auto bound = blend_bound(pixel, shift == red_shift);
        const int32_t gap = std::abs(channel(software, shift) - channel(card, shift));
        return bound && gap <= std::max(*bound, least);
    });
}

LadderCounts compare_renderers(
    std::span<const uint32_t> software,
    std::span<const uint32_t> card,
    const present::scene::BlendMap& map,
    const LadderField& field
) {
    if (software.size() != map.pixels.size() || card.size() != map.pixels.size() ||
        field.desktop.size() != map.pixels.size())
        throw std::runtime_error("The renderers' pictures differ in size.");
    LadderCounts counts;
    bool first_is_mesh = false;
    counts.field = static_cast<std::size_t>(field.width) * static_cast<std::size_t>(field.height);
    const auto at = [&](int32_t x, int32_t y) {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(map.width) +
               static_cast<std::size_t>(x);
    };
    // Looks at the pixel and those around it on the battlefield.
    const auto around = [&](int32_t x, int32_t y, auto&& found) {
        for (int32_t row = std::max(0, y - 1); row <= std::min(field.height - 1, y + 1); ++row)
            for (int32_t column = std::max(0, x - 1); column <= std::min(field.width - 1, x + 1);
                 ++column)
                if (found(at(column, row)))
                    return true;
        return false;
    };
    for (int32_t y = 0; y < map.height; ++y) {
        for (int32_t x = 0; x < map.width; ++x) {
            const auto i = at(x, y);
            if (same_colour(software[i], card[i]))
                continue;
            const auto& pixel = map.pixels[i];
            std::size_t* count = &counts.opaque;
            const bool battlefield = x < field.width && y < field.height && field.desktop[i] == 0;
            if (battlefield) {
                const bool mesh = around(x, y, [&](std::size_t n) { return map.pixels[n].mesh; });
                if (within_bound(software[i], card[i], pixel, mesh ? mesh_levels : 0))
                    continue;
                // A line may lie a pixel off: each of its pixels has its
                // colour beside it on the card, and what the card draws
                // beside one has the line's.
                if (around(x, y, [&](std::size_t n) {
                        const auto& beside = map.pixels[n];
                        return pixel.line
                                   ? within_bound(software[i], card[n], pixel, 0)
                                   : beside.line && within_bound(software[n], card[i], beside, 0);
                    }))
                    continue;
                const bool mixed = pixel.half != 0 || pixel.weighted != 0 || pixel.faded_tile;
                count = mesh ? &counts.mesh : mixed ? &counts.blended : &counts.opaque;
                if (!mesh && (on_seam(x + field.camera_x) || on_seam(y + field.camera_y)))
                    ++counts.seams;
            }
            ++*count;
            // The mesh pixels have an allowance; name one only when no other is over.
            const bool counted_mesh = count == &counts.mesh;
            if (counts.first.empty() || (first_is_mesh && !counted_mesh)) {
                first_is_mesh = counted_mesh;
                std::ostringstream text;
                text << "pixel " << x << ',' << y << " is " << std::hex << card[i]
                     << ", Software's " << software[i] << std::dec << ", mixed " << int{pixel.half}
                     << " by half and " << int{pixel.weighted} << " by weight"
                     << (pixel.faded_tile ? " under a fading tile" : "");
                counts.first = text.str();
            }
        }
    }
    return counts;
}

void report_ladder(std::ostream& report, const LadderCounts& counts) {
    report << "Blend rule: outside it " << counts.opaque << " opaque, " << counts.blended
           << " blended and " << counts.mesh << " mesh pixels of " << counts.field << ", "
           << counts.seams << " on a seam.\n";
    if (!counts.within()) {
        std::ostringstream text;
        text << "full-3d differs from Software: " << counts.opaque << " opaque, " << counts.blended
             << " blended and " << counts.mesh << " mesh pixels of " << counts.field
             << " outside the blend rule, " << counts.seams << " on a seam; " << counts.first;
        throw std::runtime_error(text.str());
    }
    report << "Renderer ladder: full-3d, 0 pixels outside the blend rule.\n";
}

void report_same(
    std::ostream& report,
    std::string_view renderer,
    std::span<const uint32_t> software,
    std::span<const uint32_t> other
) {
    if (!std::ranges::equal(software, other, same_colour))
        throw std::runtime_error(std::string(renderer) + " differs from Software.");
    report << "Renderer ladder: " << renderer << ", 0 differing pixels.\n";
}

} // namespace oa::kingdoms::app
