// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rule that holds the card's picture to Software's: how much each mix can
// lose, which pixels each mix reaches, and the fog drawn both ways.

#include "renderer_ladder.hpp"

#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/core/renderer_resources.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/kingdoms/present/scene/replay.hpp"
#include "oa/kingdoms/sim/visibility.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scene_card.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <utility>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace core = present::core;
namespace scene = present::scene;
namespace vis = sim::visibility;
using present::surface::Frame;
using Pixel = scene::BlendMap::Pixel;

/// The game's device over a small frame of one sample.
struct Device {
    Frame frame;
    core::ImageBuffers buffers{};
    core::TextureCounts counts{};
    KingdomsSoftwareBackend record{};
    core::SoftwareBackend backend{record, frame, buffers, counts};
    scene::BlendMap map;

    Device(int32_t width, int32_t height, uint16_t sample)
        : frame(width, height), map(width, height) {
        frame.set_clip(0, 0, width, height);
        std::fill_n(frame.pixels(), frame.pixel_count(), sample);
        // The battle's device takes the fast fills.
        backend.fast_fill = true;
    }

    void draw(std::span<const scene::DeviceQuad> quads) {
        scene::replay_quads(quads, backend, {}, &map);
    }

    [[nodiscard]] const Pixel& at(int32_t x, int32_t y) const {
        return map.pixels[static_cast<std::size_t>(y * map.width + x)];
    }
};

/// An untextured rectangle.
scene::DeviceQuad rectangle(int32_t left, int32_t top, int32_t right, int32_t bottom) {
    scene::DeviceQuad quad;
    const auto place = [&](std::size_t corner, int32_t x, int32_t y) {
        quad.vertices[corner].x = static_cast<float>(x);
        quad.vertices[corner].y = static_cast<float>(y);
    };
    place(0, left, top);
    place(1, right, top);
    place(2, right, bottom);
    place(3, left, bottom);
    return quad;
}

/// A shadow under a picture under the shroud: what covers a pixel takes away
/// what was mixed there before it.
void check_mixes() {
    constexpr uint32_t yes = 1;
    Device device(16, 4, 0x7fff);
    auto shadow = rectangle(0, 0, 8, 4);
    shadow.blend = yes;
    auto picture = rectangle(4, 0, 12, 4);
    picture.mesh = 1;
    auto shroud = rectangle(0, 0, 16, 2);
    shroud.blend = yes;
    device.draw(std::array{shadow, picture, shroud});
    OA_CHECK(device.at(1, 0).half == 2 && !device.at(1, 0).mesh);
    OA_CHECK(device.at(1, 3).half == 1);
    OA_CHECK(device.at(6, 0).half == 1 && device.at(6, 0).mesh);
    OA_CHECK(device.at(6, 3).half == 0 && device.at(6, 3).mesh);
    OA_CHECK(device.at(14, 0).half == 1 && !device.at(14, 0).mesh);
    OA_CHECK(device.at(14, 3).half == 0 && device.at(14, 3).weighted == 0);

    // A fading tile is shaded in pairs from its left edge where the part of
    // it that shows is an even number of pixels wide.
    auto tile = rectangle(3, 0, 9, 4);
    tile.blend = tile.weighted = yes;
    for (const int32_t right : {9, 8}) {
        Device under(16, 4, 0x7fff);
        tile.vertices[1].x = tile.vertices[2].x = static_cast<float>(right);
        under.draw(std::array{tile});
        for (int32_t x = 0; x < 16; ++x) {
            const bool inside = x >= 3 && x < right;
            OA_CHECK(under.at(x, 1).faded_tile == inside);
            OA_CHECK(under.at(x, 1).pair_first == (inside && right == 9 && (x - 3) % 2 == 0));
            OA_CHECK(under.at(x, 1).half == 0 && under.at(x, 1).weighted == 0);
        }
    }
}

/// What each number of mixes can cost a channel.
void check_bounds() {
    const auto bound = [](uint8_t half, uint8_t weighted, bool tile, bool pair, bool red) {
        Pixel pixel;
        pixel.half = half;
        pixel.weighted = weighted;
        pixel.faded_tile = tile;
        pixel.pair_first = pair;
        return app::blend_bound(pixel, red).value_or(-1);
    };
    OA_CHECK(bound(0, 0, false, false, false) == 0);
    constexpr std::array none{9, 13, 15, 16, 17, 17};
    for (std::size_t half = 1; half <= none.size(); ++half)
        OA_CHECK(bound(static_cast<uint8_t>(half), 0, false, false, true) == none[half - 1]);
    constexpr std::array one{9, 16, 20, 23, 24, 24};
    constexpr std::array pair{17, 24, 28, 30, 31, 31};
    constexpr std::array pair_and_one{24, 31, 35, 37, 38, 38};
    for (uint8_t half = 0; half < one.size(); ++half) {
        OA_CHECK(bound(half, 1, false, false, false) == one[half]);
        OA_CHECK(bound(half, 0, true, false, true) == one[half]);
        // Only red loses the bit, and only on the first pixel of a pair.
        OA_CHECK(bound(half, 0, true, true, false) == one[half]);
        OA_CHECK(bound(half, 0, true, true, true) == pair[half]);
        OA_CHECK(bound(half, 1, true, true, true) == pair_and_one[half]);
    }
    constexpr std::array two{16, 24, 28, 30, -1};
    for (uint8_t half = 0; half < two.size(); ++half) {
        OA_CHECK(bound(half, 2, false, false, false) == two[half]);
        OA_CHECK(bound(half, 1, true, false, false) == two[half]);
    }
    OA_CHECK(bound(0, 3, false, false, false) == -1);
    OA_CHECK(bound(0, 2, true, true, true) == -1);
}

/// Two pictures of a battlefield of 40 by 32 with a panel beside it.
struct Pictures {
    static constexpr int32_t width = 48;
    static constexpr int32_t height = 32;
    std::vector<uint32_t> software = std::vector<uint32_t>(std::size_t{width} * height, 0xff404040);
    std::vector<uint32_t> card = software;
    std::vector<uint16_t> desktop = std::vector<uint16_t>(software.size());
    scene::BlendMap map{width, height};

    [[nodiscard]] static std::size_t place(int32_t x, int32_t y) {
        return static_cast<std::size_t>(y * width + x);
    }

    [[nodiscard]] app::LadderCounts compare() const {
        return app::compare_renderers(software, card, map, {40, height, 5, 5, desktop});
    }
};

/// Which pixel counts as what, and which counts end the comparison.
void check_comparison() {
    {
        Pictures same;
        // Only the colour counts.
        same.card[7] &= 0x00ffffff;
        const auto counts = same.compare();
        OA_CHECK(counts.within() && counts.opaque == 0 && counts.first.empty());
        OA_CHECK(counts.field == 40 * 32);
    }
    {
        Pictures plain;
        // One level apart with nothing mixed; the ground's squares meet at 27.
        plain.card[Pictures::place(10, 10)] = 0xff404041;
        auto counts = plain.compare();
        OA_CHECK(counts.opaque == 1 && counts.seams == 0 && !counts.within());
        OA_CHECK(counts.first.find("pixel 10,10 ") == 0);
        plain.card[Pictures::place(27, 10)] = 0xff404041;
        counts = plain.compare();
        OA_CHECK(counts.opaque == 2 && counts.seams == 1);
        // A panel's pixel is never the battlefield's, on it or beside it.
        Pictures panel;
        panel.map.pixels[Pictures::place(44, 3)].half = 1;
        panel.card[Pictures::place(44, 3)] = 0xff404041;
        panel.map.pixels[Pictures::place(4, 3)].half = 1;
        panel.desktop[Pictures::place(4, 3)] = 0x7fff;
        panel.card[Pictures::place(4, 3)] = 0xff404041;
        OA_CHECK(panel.compare().opaque == 2);
    }
    {
        Pictures mixed;
        const auto at = Pictures::place(12, 12);
        mixed.map.pixels[at].half = 1;
        mixed.card[at] = 0xff494940;
        OA_CHECK(mixed.compare().within());
        mixed.card[at] = 0xff4a4040;
        const auto counts = mixed.compare();
        OA_CHECK(counts.blended == 1 && counts.opaque == 0 && !counts.within());
        // The pixel beside it was not mixed.
        mixed.card[at] = 0xff404040;
        mixed.card[at + 1] = 0xff414040;
        OA_CHECK(mixed.compare().opaque == 1);
    }
    {
        // A line of Software's on column 20, the card's on 21, then on 22.
        Pictures line;
        for (int32_t y = 0; y < Pictures::height; ++y) {
            line.software[Pictures::place(20, y)] = 0xffff0000;
            line.map.pixels[Pictures::place(20, y)].line = true;
            line.card[Pictures::place(21, y)] = 0xffff0000;
        }
        OA_CHECK(line.compare().within());
        for (int32_t y = 0; y < Pictures::height; ++y)
            std::swap(line.card[Pictures::place(21, y)], line.card[Pictures::place(22, y)]);
        OA_CHECK(line.compare().opaque == 2 * Pictures::height);
    }
    {
        // Six of 1280 pixels at models may lie outside, and two levels are none.
        Pictures model;
        for (int32_t x = 1; x < 13; x += 2)
            for (int32_t beside = 0; beside < 2; ++beside)
                model.map.pixels[Pictures::place(x + beside, 5)].mesh = true;
        for (int32_t x = 1; x < 7; ++x)
            model.card[Pictures::place(x, 5)] = 0xffffffff;
        model.card[Pictures::place(8, 5)] = 0xff424242;
        auto counts = model.compare();
        OA_CHECK(counts.mesh == 6 && counts.opaque == 0 && counts.within());
        model.card[Pictures::place(8, 5)] = 0xff434242;
        counts = model.compare();
        OA_CHECK(counts.mesh == 7 && !counts.within());
    }
}

/// The fog of a view, as the game's walk submits it.
struct Fog {
    scene::KingdomsFrame frame{};
    Device device{1, 1, 0}; ///< keeps the mix the walk asks for
};

/// Fills a view's fog over random patches of ground never seen, seen before
/// and in view.
///
/// @param width of the view
/// @param random picks the patches and the view's place
/// @param pick returns a number under its argument
template <class Pick>
std::unique_ptr<Fog> random_fog(int32_t width, int32_t height, Pick&& pick) {
    constexpr int32_t cells = 24;
    vis::ShroudDevice device{};
    device.manager = [](void* context) -> void* { return context; };
    device.lock = [](void*, void* manager) -> void* { return manager; };
    device.unlock = [](void*, void*) {};
    device.set_primitive = [](void* context, void*, int32_t kind) {
        static_cast<Fog*>(context)->device.backend.set_state(kind);
    };
    device.draw = [](void* context, void*, uint32_t, const vis::ShroudCorner* corners) {
        auto& fog = *static_cast<Fog*>(context);
        core::HandlerQuad quad{};
        static_assert(sizeof(quad) == 4 * sizeof(vis::ShroudCorner));
        std::memcpy(quad.data(), corners, sizeof(quad));
        scene::record_shroud(fog.frame, quad, fog.device.record);
    };
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = game->map_tiles_y = 2 * cells;
    game->map_x = std::bit_cast<float>(width);
    game->map_y = std::bit_cast<float>(height);
    KingdomsPlayer seat{};
    seat.los_pitch = cells;
    KingdomsMatchSettings settings{};
    settings.los_on = 1;
    std::vector<uint16_t> seen(std::size_t{cells} * cells, 1);
    std::vector<uint8_t> watched(seen.size(), 1);
    for (int32_t patch = 12; patch > 0; --patch) {
        const int32_t left = pick(cells);
        const int32_t upper = pick(cells);
        const bool black = pick(2) != 0;
        for (int32_t z = upper; z < std::min(upper + 1 + pick(5), cells); ++z)
            for (int32_t x = left; x < std::min(left + 1 + pick(6), cells); ++x) {
                const auto at = static_cast<std::size_t>(z * cells + x);
                seen[at] = black ? 0 : 1;
                watched[at] = 0;
            }
    }
    auto fog = std::make_unique<Fog>();
    game->view_x = pick(400);
    const int32_t row = pick(400);
    game->view_y = row - 0x40; // the walk counts its rows from 64 pixels above
    fog->frame.view.width = width;
    fog->frame.view.height = height;
    fog->frame.view.clip = {0, 0, width, height};
    fog->frame.view.camera_x = game->view_x;
    fog->frame.view.camera_y = row;
    fog->frame.shown_map_width = cells * vis::shroud_cell_pixels;
    fog->frame.shown_map_height = cells * vis::shroud_cell_pixels;
    device.context = fog.get();
    vis::draw_shroud_cells(*game, settings, seat, seen.data(), watched.data(), {}, device);
    return fog;
}

/// The card's fog hides the share of the ground Software's does, in the same
/// steps, on tiles cut at any side of the view.
void check_fog() {
    constexpr int32_t width = 201;
    constexpr int32_t height = 168;
    constexpr uint16_t white = 0x7fff;
    std::mt19937 random(28); // NOLINT(cert-msc32-c,cert-msc51-cpp): the same grids every run
    const auto pick = [&](int32_t count) {
        return static_cast<int32_t>(random() % static_cast<uint32_t>(count));
    };
    const scene::KingdomsRenderProfile profile;
    oa::test::SceneCard card(width, height);
    const std::vector<uint16_t> desktop(std::size_t{width} * height);
    std::size_t faded = 0;
    std::size_t pairs = 0;
    for (int32_t round = 0; round < 40; ++round) {
        const auto fog = random_fog(width, height, pick);
        const uint16_t sample = round % 2 == 0 ? white : static_cast<uint16_t>(pick(white));
        Device device(width, height, sample);
        device.draw(fog->frame.shroud);
        auto inputs = card.inputs(fog->frame, profile.rules);
        inputs.sprites.view.camera_x = fog->frame.view.camera_x;
        inputs.sprites.view.camera_y = fog->frame.view.camera_y;
        const auto ground = scene::widen_sample(sample);
        card.draw(inputs, {ground[0], ground[1], ground[2]});
        std::vector<uint32_t> software;
        std::vector<uint32_t> drawn;
        for (int32_t y = 0; y < height; ++y)
            for (int32_t x = 0; x < width; ++x) {
                const auto left = device.frame.pixels()[y * device.frame.stride() + x];
                const auto wide = scene::widen_sample(left);
                const auto shown = card.at(x, y);
                software.push_back(uint32_t{wide[0]} << 16 | uint32_t{wide[1]} << 8 | wide[2]);
                drawn.push_back(uint32_t{shown[0]} << 16 | uint32_t{shown[1]} << 8 | shown[2]);
                const auto& pixel = device.at(x, y);
                faded += pixel.faded_tile;
                pairs += pixel.pair_first;
                // Over white a share of n in 32 leaves n - 1 in 5 bits of green,
                // and n / 32 of 255, less a level or two, on the card.
                constexpr int32_t full = 31;
                const int32_t green = (left >> 5) & full;
                if (sample == white && pixel.faded_tile && green != 0 && green != full)
                    OA_CHECK((shown[1] * 32 + 255) / 255 == green + 1);
            }
        const auto counts = app::compare_renderers(
            software,
            drawn,
            device.map,
            {width, height, fog->frame.view.camera_x, fog->frame.view.camera_y, desktop}
        );
        if (!counts.within())
            std::cerr << "round " << round << ": " << counts.first << '\n';
        OA_CHECK(counts.within() && counts.mesh == 0);
    }
    // The views reach tiles shaded in pairs and tiles shaded pixel by pixel.
    OA_CHECK(pairs > 10000 && faded > 2 * pairs + 10000);
}

} // namespace

int main() {
    check_mixes();
    check_bounds();
    check_comparison();
    check_fog();
    return oa::test::check_exit_status();
}
