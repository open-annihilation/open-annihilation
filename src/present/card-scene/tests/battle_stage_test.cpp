// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One battle's stage (battle_stage.hpp) on SDL's software renderer, with a
// frame and rules made here: sprites read through the palette of their own
// use and set, a picture of 16-bit samples, a picture that fades by the
// game's steps, and the fog of a game that darkens what is out of sight, in
// its place among the draws and up to the battlefield's edges.

#include "oa/present/card_scene/battle_stage.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scene_card.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace {

namespace scene = oa::present::scene;
using oa::present::ColourTables;
using oa::present::PictureUse;

using Colour = oa::test::CardColour;

constexpr int32_t canvas_width = 160;
constexpr int32_t canvas_height = 128;
constexpr int32_t side = 8;
constexpr uint8_t ink = 7;
constexpr Colour ground{200, 120, 64};
constexpr Colour first_ink{10, 20, 30};
constexpr Colour second_ink{90, 80, 70};

/// Two palettes that differ in the ink, one for each colour set of effects.
struct Rules {
    std::array<std::array<uint8_t, 1024>, 2> palettes{};
    std::array<uint8_t, 256> gray{};
    oa::present::GameRenderProfile profile{};

    Rules() {
        for (std::size_t channel = 0; channel < 3; ++channel) {
            palettes[0][ink * 4 + channel] = first_ink[channel];
            palettes[1][ink * 4 + channel] = second_ink[channel];
        }
        profile.context = this;
        profile.colours = [](void* context, PictureUse use, uint8_t set) {
            const auto& rules = *static_cast<Rules*>(context);
            ColourTables colours;
            colours.palette = rules.palettes[use == PictureUse::effect ? set : 0];
            colours.gray = rules.gray;
            return colours;
        };
        profile.fog.explored = oa::present::ExploredLook::darkened;
        profile.fog.darkness = 0x80;
        profile.fog.corner_darkness = 0x78;
        profile.blend_steps = 32;
    }

    Rules(const Rules&) = delete;
    Rules& operator=(const Rules&) = delete;
};

/// A frame of the canvas's size and the card it is drawn on.
struct Fixture : oa::test::SceneCard {
    Rules rules;
    scene::Frame frame;
    oa::formats::gaf::RenderedFrame square;

    Fixture() : SceneCard(canvas_width, canvas_height) {
        fit(frame);
        square.width = side;
        square.height = side;
        square.pixels.assign(std::size_t{side} * side, ink);
        square.coverage.assign(std::size_t{side} * side, 1);
    }

    /// Adds a square to the frame and returns it.
    scene::SpriteDraw& add(int32_t x, int32_t y) {
        frame.draws.push_back(
            {scene::DrawKind::sprite, static_cast<uint32_t>(frame.sprites.size())}
        );
        scene::SpriteDraw sprite;
        sprite.frame = &square;
        sprite.place = {x, y};
        sprite.key = 1;
        sprite.use = PictureUse::effect;
        frame.sprites.push_back(sprite);
        return frame.sprites.back();
    }

    /// Draws the frame over the ground's colour.
    void draw() { SceneCard::draw(inputs(frame, rules.profile), ground); }
};

/// Tells whether two colours differ by no more than a blend's rounding.
bool near(const Colour& drawn, const Colour& expected, int most) {
    bool same = true;
    for (std::size_t channel = 0; channel < drawn.size(); ++channel)
        same = same && std::abs(int{drawn[channel]} - int{expected[channel]}) <= most;
    return same;
}

/// The colour left where a share of 32nds of a colour lies over another.
Colour mixed(const Colour& over, const Colour& under, int steps) {
    Colour out{};
    for (std::size_t channel = 0; channel < out.size(); ++channel)
        out[channel] =
            static_cast<uint8_t>((over[channel] * steps + under[channel] * (32 - steps)) / 32);
    return out;
}

/// One picture in two sets is two cells of its own colours, and never greyed
/// by a fog that darkens.
void test_sprite_palettes() {
    Fixture fixture;
    fixture.add(10, 10).on_map = true;
    fixture.add(30, 10).colour_set = 1;
    std::vector<scene::FogTile> tiles(20);
    fixture.frame.fog.width = 5;
    fixture.frame.fog.height = 4;
    fixture.frame.fog.tiles = tiles;
    fixture.draw();
    OA_CHECK(fixture.at(12, 12) == first_ink);
    OA_CHECK(fixture.at(32, 12) == second_ink);
    OA_CHECK(fixture.at(25, 12) == ground);
    OA_CHECK(fixture.stage.sprites().sprites == 2 && fixture.stage.sprites().greyed == 0);
    OA_CHECK(fixture.stage.sprite_pages().memory().frames == 2);
    // A new palette of the second set leaves the first set's cell.
    fixture.rules.palettes[1][ink * 4] = 99;
    fixture.draw();
    OA_CHECK(fixture.at(12, 12) == first_ink);
    OA_CHECK((fixture.at(32, 12) == Colour{99, second_ink[1], second_ink[2]}));
}

/// A picture of samples leaves out 0 alone, whatever a sample's highest bit,
/// and shows the others as the game widens them.
void test_packed_sprite() {
    const std::array<uint16_t, 4> samples{0x7C00, 0x0000, 0x8000, 0x03E1};
    scene::PackedPicture picture;
    picture.pixels = samples.data();
    picture.width = 4;
    picture.height = 1;
    picture.origin_x = 1;
    picture.format = scene::PackedFormat::argb1555;
    Fixture fixture;
    auto& sprite = fixture.add(21, 10);
    sprite.frame = nullptr;
    sprite.packed = &picture;
    fixture.draw();
    OA_CHECK((fixture.at(20, 10) == Colour{255, 0, 0}));
    OA_CHECK(fixture.at(21, 10) == ground);
    OA_CHECK((fixture.at(22, 10) == Colour{0, 0, 0}));
    OA_CHECK((fixture.at(23, 10) == Colour{0, 255, 8}));
    fixture.stage.end_match();
    fixture.rules.profile.widen_sample = [](uint16_t sample) noexcept {
        return Colour{static_cast<uint8_t>(sample >> 10 & 0x1F), 5, 6};
    };
    fixture.draw();
    OA_CHECK((fixture.at(20, 10) == Colour{31, 5, 6}));
}

/// A strength of a picture's own is lowered to the game's steps: 135 is 16 of
/// 32, exactly half, where 135 of 255 is 0.53.
void test_faded_sprite() {
    Fixture fixture;
    fixture.add(10, 10).opacity = 135;
    fixture.add(30, 10).opacity = 255;
    fixture.add(50, 10).opacity = 7;
    fixture.draw();
    OA_CHECK(near(fixture.at(12, 12), mixed(first_ink, ground, 16), 1));
    OA_CHECK(near(fixture.at(32, 12), mixed(first_ink, ground, 31), 1));
    OA_CHECK(fixture.at(52, 12) == ground);
    fixture.rules.profile.blend_steps = 0;
    fixture.draw();
    OA_CHECK(fixture.at(32, 12) == first_ink);
}

/// The fog lies over the draws before it and under those after it: black
/// where nothing was seen, half black where it is out of sight, and between
/// them the shares of the corners.
void test_shroud() {
    Fixture fixture;
    fixture.add(4, 4);
    fixture.add(16, 4);
    fixture.frame.fog_start = 1;
    // Tiles of 32 from 8 pixels left of the canvas: never seen, out of sight
    // twice, then one that fades from never seen on its left to in sight.
    constexpr uint8_t all = scene::fog_mask_full;
    std::vector<scene::FogTile> tiles(24);
    tiles[0].unmapped = all;
    tiles[1].unseen = all;
    tiles[2].unseen = all;
    tiles[3].unmapped = scene::fog_corner_top_left | scene::fog_corner_bottom_left;
    // In the second row, a tile out of sight along its top alone.
    tiles[6 + 1].unseen = scene::fog_corner_top_left | scene::fog_corner_top_right;
    scene::FogDraw& fog = fixture.frame.fog;
    fog.width = 6;
    fog.height = 4;
    fog.offset_x = -8;
    fog.tiles = tiles;
    fixture.draw();
    const auto& counts = fixture.stage.shroud();
    OA_CHECK(counts.unseen == 1 && counts.explored == 1 && counts.mixed == 2);
    OA_CHECK(counts.refused == 0);
    constexpr Colour black{};
    OA_CHECK(fixture.at(6, 6) == black);
    OA_CHECK(fixture.at(18, 6) == first_ink);
    OA_CHECK(near(fixture.at(30, 20), mixed(black, ground, 16), 1));
    OA_CHECK(near(fixture.at(80, 20), mixed(black, ground, 16), 1));
    // The fading tile starts at 88. Its shown part is 0 at the left and 255
    // of 256 at the right, so a pair of pixels gains 255 / 16 of 256: the
    // pair at 88 + 2n shows floor(255 n / 128) of 32.
    for (int pair = 0; pair < 16; ++pair) {
        const int shown = 255 * pair / 128;
        for (int pixel = 0; pixel < 2; ++pixel)
            OA_CHECK(
                near(fixture.at(88 + 2 * pair + pixel, 20), mixed(black, ground, 32 - shown), 1)
            );
    }
    // Along its top the other tile shows 255 - 120 of 256: 16 of 32, and it
    // clears down to 31 of 32 at its last rows.
    OA_CHECK(near(fixture.at(30, 32), mixed(black, ground, 16), 1));
    OA_CHECK(near(fixture.at(30, 63), mixed(black, ground, 1), 1));
    OA_CHECK(fixture.at(30, 64) == ground);
    // Stretched to the map's edge, the first column's tiles start a tile
    // further left and are worked out over all that shows.
    tiles.assign(24, {});
    tiles[0].unmapped = scene::fog_corner_top_left | scene::fog_corner_bottom_left;
    fog.offset_x = 16;
    fog.wide_left = true;
    fixture.draw();
    OA_CHECK(fixture.stage.shroud().mixed == 1);
    OA_CHECK(fixture.at(0, 20) == black);
    for (int pair = 0; pair < 24; ++pair)
        OA_CHECK(near(
            fixture.at(2 * pair, 20),
            mixed(black, ground, 32 - ((255 * 65536 / 48) * 2 * pair >> 19)),
            1
        ));
    OA_CHECK(fixture.at(48, 20) == ground);
}

/// Never seen ground is black up to the battlefield's last column and row,
/// at a zoom that ends inside a map pixel, where the view has moved on from
/// the camera the fog was built for, and where it begins inside a map pixel.
void test_shroud_edges() {
    Fixture fixture;
    std::vector<scene::FogTile> tiles(64);
    for (scene::FogTile& tile : tiles)
        tile.unmapped = scene::fog_mask_full;
    fixture.frame.fog_start = 0;
    scene::FogDraw& fog = fixture.frame.fog;
    fog.width = 8;
    fog.height = 8;
    fog.offset_x = -scene::fog_tile_pixels;
    fog.offset_z = -scene::fog_tile_pixels;
    fog.tiles = tiles;
    constexpr Colour black{};
    constexpr float zoom = 2.7F;
    // The view's size in whole map pixels, rounded: 59.3 by 47.4 of them show.
    fixture.frame.view.clip = {0, 0, 59, 47};
    for (const int32_t moved : {0, 20, -20}) {
        for (const double part : {0.0, 0.9}) {
            // The map is wider than the view, and starts further up and left.
            constexpr int32_t camera = 100;
            fixture.frame.shown_map_width = 1000;
            fixture.frame.shown_map_height = 1000;
            fog.camera_x = fog.camera_y = camera;
            auto inputs = fixture.inputs(fixture.frame, fixture.rules.profile);
            inputs.sprites.view.zoom = zoom;
            inputs.sprites.view.camera_x = camera + moved;
            inputs.sprites.view.camera_y = camera + moved;
            inputs.sprites.view.offset = {part, part};
            fixture.SceneCard::draw(inputs, ground);
            for (int32_t x = 0; x < canvas_width; ++x)
                OA_CHECK(fixture.at(x, 0) == black && fixture.at(x, canvas_height - 1) == black);
            for (int32_t y = 0; y < canvas_height; ++y)
                OA_CHECK(fixture.at(0, y) == black && fixture.at(canvas_width - 1, y) == black);
        }
    }
}

} // namespace

int main() {
    test_sprite_palettes();
    test_packed_sprite();
    test_faded_sprite();
    test_shroud();
    test_shroud_edges();
    return oa::test::check_exit_status();
}
