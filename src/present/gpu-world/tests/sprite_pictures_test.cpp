// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A feature and an explosion drawn from truecolour frames, each compared
// with a stored frame. The frame that is drawn is the one the original
// animation is showing, and it changes when that animation's duration says.
#include "oa/present/gpu_world.hpp"
#include "oa/sim/sprite_animation.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

namespace gw = oa::present::gpu_world;
namespace materials = oa::present::materials;
namespace anim = oa::sim::sprite_animation;

constexpr uint32_t feature_width = 6;
constexpr uint32_t feature_height = 4;
constexpr uint8_t ground[] = {10, 20, 30, 255};

/// The feature's 4 by 2 picture. Two texels are clear, one is half blue,
/// one is a quarter red, and the rest are opaque.
constexpr uint8_t feature_picture[] = {
    255, 0, 0, 255, 0,  255, 0,  0,   0,  0, 255, 128, 255, 255, 0, 255,
    0,   0, 0, 0,   10, 10,  10, 255, 80, 0, 0,   64,  0,   0,   0, 255,
};

/// The feature drawn at hotspot (2, 2) on a 6 by 4 ground of (10, 20, 30).
/// The clear texels leave the ground. The half-blue texel blends to
/// (4, 9, 142) and the quarter-red texel to (27, 14, 22).
constexpr uint8_t stored_feature[] = {
    10,  20,  30, 255, 10, 20, 30, 255, 10,  20, 30, 255, 10, 20, 30, 255, 10, 20, 30,  255,
    10,  20,  30, 255, 10, 20, 30, 255, 255, 0,  0,  255, 10, 20, 30, 255, 4,  9,  142, 255,
    255, 255, 0,  255, 10, 20, 30, 255, 10,  20, 30, 255, 10, 20, 30, 255, 10, 10, 10,  255,
    27,  14,  22, 255, 0,  0,  0,  255, 10,  20, 30, 255, 10, 20, 30, 255, 10, 20, 30,  255,
    10,  20,  30, 255, 10, 20, 30, 255, 10,  20, 30, 255, 10, 20, 30, 255,
};

/// The feature's second frame: clear at the first texel, opaque blue after.
constexpr uint8_t second_picture[] = {
    0, 0, 0,   0,   0, 0, 200, 255, 0, 0, 200, 255, 0, 0, 200, 255,
    0, 0, 200, 255, 0, 0, 200, 255, 0, 0, 200, 255, 0, 0, 200, 255,
};

/// That second frame on the same ground, at the same hotspot.
constexpr uint8_t stored_second[] = {
    10, 20, 30,  255, 10, 20, 30,  255, 10, 20, 30, 255, 10, 20, 30,  255, 10, 20, 30,  255,
    10, 20, 30,  255, 10, 20, 30,  255, 10, 20, 30, 255, 0,  0,  200, 255, 0,  0,  200, 255,
    0,  0,  200, 255, 10, 20, 30,  255, 10, 20, 30, 255, 0,  0,  200, 255, 0,  0,  200, 255,
    0,  0,  200, 255, 0,  0,  200, 255, 10, 20, 30, 255, 10, 20, 30,  255, 10, 20, 30,  255,
    10, 20, 30,  255, 10, 20, 30,  255, 10, 20, 30, 255, 10, 20, 30,  255,
};

/// The explosion's 3 by 1 picture. The middle texel is clear.
constexpr uint8_t explosion_picture[] = {
    255,
    255,
    255,
    200,
    0,
    128,
    0,
    0,
    5,
    5,
    5,
    255,
};

/// The explosion drawn at (1, 1) on a 5 by 3 ground of (1, 2, 3). The
/// white texel of alpha 200 blends to (200, 200, 200). The clear texel
/// leaves the ground.
constexpr uint8_t stored_explosion[] = {
    1, 2, 3, 255, 1,   2,   3,   255, 1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255,
    1, 2, 3, 255, 200, 200, 200, 255, 1, 2, 3, 255, 5, 5, 5, 255, 1, 2, 3, 255,
    1, 2, 3, 255, 1,   2,   3,   255, 1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255,
};

/// The same feature rectangle drawn from the palette: index 1 opaque,
/// and the second row's first pixel uncovered.
constexpr uint8_t stored_palette[] = {
    10, 20, 30, 255, 10, 20, 30, 255, 10, 20, 30, 255, 10, 20, 30, 255, 10, 20, 30, 255,
    10, 20, 30, 255, 10, 20, 30, 255, 8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255,
    8,  16, 24, 255, 10, 20, 30, 255, 10, 20, 30, 255, 10, 20, 30, 255, 40, 0,  0,  255,
    40, 0,  0,  255, 40, 0,  0,  255, 10, 20, 30, 255, 10, 20, 30, 255, 10, 20, 30, 255,
    10, 20, 30, 255, 10, 20, 30, 255, 10, 20, 30, 255, 10, 20, 30, 255,
};

/// How long the feature's two frames stay up, in animation ticks.
constexpr uint16_t first_duration = 4;
constexpr uint16_t second_duration = 3;

bool same_bytes(const uint8_t* left, const uint8_t* right, std::size_t count) {
    return std::memcmp(left, right, count) == 0;
}

std::vector<uint8_t> fill(uint32_t width, uint32_t height, const uint8_t texel[4]) {
    std::vector<uint8_t> pixels(std::size_t{width} * height * gw::texel_bytes);
    for (std::size_t offset = 0; offset < pixels.size(); offset += gw::texel_bytes)
        std::memcpy(pixels.data() + offset, texel, 4);
    return pixels;
}

oa::Palette game_palette() {
    oa::Palette palette{};
    palette.entries[1] = {8, 16, 24, 0};
    palette.entries[2] = {40, 0, 0, 0};
    return palette;
}

oa::formats::gaf::RenderedFrame feature_frame() {
    oa::formats::gaf::RenderedFrame frame;
    frame.width = 4;
    frame.height = 2;
    frame.origin_x = 1;
    frame.origin_y = 1;
    frame.pixels = {1, 1, 1, 1, 0, 2, 2, 2};
    frame.coverage = {1, 1, 1, 1, 0, 1, 1, 1};
    return frame;
}

oa::formats::gaf::RenderedFrame explosion_frame() {
    oa::formats::gaf::RenderedFrame frame;
    frame.width = 3;
    frame.height = 1;
    frame.origin_x = 0;
    frame.origin_y = 0;
    frame.pixels = {1, 1, 1};
    frame.coverage = {1, 1, 1};
    return frame;
}

/// The canvas after one draw. `drew` is false when the canvas was left as given.
struct Drawn {
    bool drew{false};
    std::vector<uint8_t> pixels{};
};

Drawn draw_on(
    std::string_view name,
    int32_t frame_index,
    const oa::formats::gaf::RenderedFrame& palette_frame,
    const std::vector<uint8_t>& background,
    uint32_t width,
    uint32_t height,
    gw::SpritePlace place,
    bool replacements,
    const materials::Lookup* lookup,
    uint32_t scale = 1
) {
    Drawn drawn;
    drawn.pixels = background;
    gw::SpriteSource source;
    source.name = name;
    source.frame = frame_index;
    source.palette_frame = &palette_frame;
    gw::SpriteCanvas canvas;
    canvas.width = width;
    canvas.height = height;
    canvas.pixels = {drawn.pixels.data(), drawn.pixels.size()};
    drawn.drew = gw::draw_sprite_frame(
        source, place, canvas, game_palette(), 1.F, replacements, lookup, scale
    );
    return drawn;
}

void install_rgba(
    materials::Lookup& lookup,
    std::string_view name,
    int32_t frame,
    const uint8_t* bytes,
    uint32_t width,
    uint32_t height
) {
    materials::TextureAsset asset;
    asset.name = name;
    asset.frame = frame;
    asset.picture = {width, height, {bytes, std::size_t{width} * height * gw::texel_bytes}};
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);
}

/// A replaced feature and a replaced explosion match their stored frames.
/// With the claim off, the feature is the palette frame instead.
void test_stored_frames() {
    const oa::formats::gaf::RenderedFrame feature = feature_frame();
    const oa::formats::gaf::RenderedFrame explosion = explosion_frame();
    const std::vector<uint8_t> feature_ground = fill(feature_width, feature_height, ground);
    constexpr uint8_t sky[] = {1, 2, 3, 255};
    const std::vector<uint8_t> explosion_ground = fill(5, 3, sky);
    const gw::SpritePlace feature_place{2, 2};
    const gw::SpritePlace explosion_place{1, 1};

    materials::Lookup lookup;
    install_rgba(lookup, "tree1", 0, feature_picture, 4, 2);
    install_rgba(lookup, "explode1", 0, explosion_picture, 3, 1);

    const Drawn ignored = draw_on(
        "tree1",
        0,
        feature,
        feature_ground,
        feature_width,
        feature_height,
        feature_place,
        false,
        &lookup
    );
    OA_CHECK(ignored.drew);
    OA_CHECK(same_bytes(ignored.pixels.data(), stored_palette, sizeof stored_palette));
    OA_CHECK(!gw::sprite_picture("tree1", 0, false, &lookup).enhanced);

    const Drawn drawn_feature = draw_on(
        "Tree1",
        0,
        feature,
        feature_ground,
        feature_width,
        feature_height,
        feature_place,
        true,
        &lookup
    );
    OA_CHECK(drawn_feature.drew);
    OA_CHECK(same_bytes(drawn_feature.pixels.data(), stored_feature, sizeof stored_feature));

    const Drawn drawn_explosion =
        draw_on("Explode1", 0, explosion, explosion_ground, 5, 3, explosion_place, true, &lookup);
    OA_CHECK(drawn_explosion.drew);
    OA_CHECK(same_bytes(drawn_explosion.pixels.data(), stored_explosion, sizeof stored_explosion));

    OA_CHECK(lookup.remove_texture("tree1"));
    const Drawn restored = draw_on(
        "tree1",
        0,
        feature,
        feature_ground,
        feature_width,
        feature_height,
        feature_place,
        true,
        &lookup
    );
    OA_CHECK(same_bytes(restored.pixels.data(), stored_palette, sizeof stored_palette));
}

/// The picture changes when the original animation's frame changes, and
/// not before its duration has run.
void test_frame_timing() {
    const oa::formats::gaf::RenderedFrame feature = feature_frame();
    const std::vector<uint8_t> feature_ground = fill(feature_width, feature_height, ground);
    const gw::SpritePlace place{2, 2};

    materials::Lookup lookup;
    install_rgba(lookup, "tree1", 0, feature_picture, 4, 2);
    install_rgba(lookup, "tree1", 1, second_picture, 4, 2);
    // An unframed picture would cover every frame. The exact frames win.
    constexpr uint8_t plain[] = {1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255,
                                 1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255};
    install_rgba(lookup, "tree1", -1, plain, 4, 2);

    oa::formats::gaf::Sequence sequence;
    sequence.name = "tree1";
    sequence.repeat_flags = 1;
    sequence.frames.resize(2);
    sequence.frames[0].duration = first_duration;
    sequence.frames[1].duration = second_duration;

    anim::Cursor cursor;
    anim::initialize(cursor, &sequence, 0);
    OA_CHECK(cursor.frame_index == 0);
    OA_CHECK(anim::frame_duration(cursor) == first_duration);

    const auto shown = [&](int32_t frame_index) {
        return draw_on(
            "tree1",
            frame_index,
            feature,
            feature_ground,
            feature_width,
            feature_height,
            place,
            true,
            &lookup
        );
    };
    const Drawn first = shown(cursor.frame_index);
    OA_CHECK(same_bytes(first.pixels.data(), stored_feature, sizeof stored_feature));

    for (uint16_t tick = 1; tick < first_duration; ++tick) {
        OA_CHECK(!anim::tick(cursor));
        OA_CHECK(cursor.frame_index == 0);
        const Drawn held = shown(cursor.frame_index);
        OA_CHECK(same_bytes(held.pixels.data(), stored_feature, sizeof stored_feature));
    }
    OA_CHECK(anim::tick(cursor));
    OA_CHECK(cursor.frame_index == 1);
    OA_CHECK(anim::frame_duration(cursor) == second_duration);
    const Drawn second = shown(cursor.frame_index);
    OA_CHECK(same_bytes(second.pixels.data(), stored_second, sizeof stored_second));

    for (uint16_t tick = 1; tick < second_duration; ++tick) {
        OA_CHECK(!anim::tick(cursor));
        OA_CHECK(cursor.frame_index == 1);
        const Drawn held = shown(cursor.frame_index);
        OA_CHECK(same_bytes(held.pixels.data(), stored_second, sizeof stored_second));
    }
    OA_CHECK(anim::tick(cursor));
    OA_CHECK(cursor.frame_index == 0);
    const Drawn wrapped = shown(cursor.frame_index);
    OA_CHECK(same_bytes(wrapped.pixels.data(), stored_feature, sizeof stored_feature));

    // A frame with no exact picture takes the unframed one.
    materials::Lookup unframed;
    install_rgba(unframed, "tree1", -1, feature_picture, 4, 2);
    const Drawn any_frame = draw_on(
        "tree1", 7, feature, feature_ground, feature_width, feature_height, place, true, &unframed
    );
    OA_CHECK(same_bytes(any_frame.pixels.data(), stored_feature, sizeof stored_feature));
}

/// A larger picture is sampled into the animation frame. A picture that is
/// not rgba8, a short canvas and a missing frame draw nothing of the
/// replacement.
void test_sampling_and_refusal() {
    oa::formats::gaf::RenderedFrame narrow;
    narrow.width = 4;
    narrow.height = 1;
    narrow.pixels = {1, 1, 1, 1};
    narrow.coverage = {1, 1, 1, 1};
    std::vector<uint8_t> source(8u * gw::texel_bytes);
    for (uint32_t texel = 0; texel < 8; ++texel) {
        source[std::size_t{texel} * gw::texel_bytes] = static_cast<uint8_t>(texel);
        source[std::size_t{texel} * gw::texel_bytes + 1] = 9;
        source[std::size_t{texel} * gw::texel_bytes + 2] = 9;
        source[std::size_t{texel} * gw::texel_bytes + 3] = 255;
    }
    materials::Lookup lookup;
    install_rgba(lookup, "smoke", 0, source.data(), 8, 1);
    constexpr uint8_t black[] = {0, 0, 0, 255};
    const std::vector<uint8_t> background = fill(4, 1, black);
    const Drawn sampled = draw_on("smoke", 0, narrow, background, 4, 1, {0, 0}, true, &lookup);
    constexpr uint8_t stored_sample[] = {
        0,
        9,
        9,
        255,
        2,
        9,
        9,
        255,
        4,
        9,
        9,
        255,
        7,
        9,
        9,
        255,
    };
    OA_CHECK(sampled.drew);
    OA_CHECK(same_bytes(sampled.pixels.data(), stored_sample, sizeof stored_sample));

    std::vector<uint8_t> scalar(4, 7);
    materials::TextureAsset data;
    data.name = "smoke";
    data.frame = 1;
    data.picture.width = 4;
    data.picture.height = 1;
    data.picture.pixels = {scalar.data(), scalar.size()};
    data.picture.format = materials::PixelFormat::r8;
    OA_CHECK(lookup.install(data).status == materials::InstallStatus::installed);
    const Drawn not_colour = draw_on("smoke", 1, narrow, background, 4, 1, {0, 0}, true, &lookup);
    constexpr uint8_t stored_index[] = {
        8, 16, 24, 255, 8, 16, 24, 255, 8, 16, 24, 255, 8, 16, 24, 255
    };
    OA_CHECK(same_bytes(not_colour.pixels.data(), stored_index, sizeof stored_index));

    const Drawn no_lookup = draw_on("smoke", 0, narrow, background, 4, 1, {0, 0}, true, nullptr);
    OA_CHECK(same_bytes(no_lookup.pixels.data(), stored_index, sizeof stored_index));

    std::vector<uint8_t> short_canvas = background;
    short_canvas.pop_back();
    const std::vector<uint8_t> short_before = short_canvas;
    gw::SpriteSource sprite;
    sprite.name = "smoke";
    sprite.frame = 0;
    sprite.palette_frame = &narrow;
    gw::SpriteCanvas canvas{4, 1, {short_canvas.data(), short_canvas.size()}};
    OA_CHECK(!gw::draw_sprite_frame(sprite, {0, 0}, canvas, game_palette(), 1.F, true, &lookup, 1));
    OA_CHECK(same_bytes(short_canvas.data(), short_before.data(), short_before.size()));

    std::vector<uint8_t> intact = background;
    sprite.palette_frame = nullptr;
    canvas.pixels = {intact.data(), intact.size()};
    OA_CHECK(!gw::draw_sprite_frame(sprite, {0, 0}, canvas, game_palette(), 1.F, true, &lookup, 1));
    OA_CHECK(same_bytes(intact.data(), background.data(), background.size()));

    narrow.coverage.clear();
    const Drawn malformed = draw_on("smoke", 1, narrow, background, 4, 1, {0, 0}, true, &lookup);
    OA_CHECK(!malformed.drew);
    OA_CHECK(same_bytes(malformed.pixels.data(), background.data(), background.size()));
}

/// A picture drawn at a whole scale. Scale 1 keeps the frame's box. Scale 2
/// draws a picture of twice that size texel for pixel, and the palette
/// fall-back as blocks. A scale outside 1 to 4 draws nothing.
void test_anchored_scale() {
    oa::formats::gaf::RenderedFrame frame;
    frame.width = 2;
    frame.height = 1;
    frame.origin_x = 1;
    frame.origin_y = 0;
    frame.pixels = {1, 1};
    frame.coverage = {1, 1};
    constexpr uint8_t picture[] = {
        10,
        0,
        0,
        255,
        20,
        0,
        0,
        255,
        30,
        0,
        0,
        255,
        40,
        0,
        0,
        255,
    };
    materials::Lookup lookup;
    install_rgba(lookup, "wide", 0, picture, 4, 1);
    constexpr uint8_t ground_texel[] = {1, 2, 3, 255};

    // Scale 1. Hotspot (2, 0) and origin 1 put the two frame pixels at
    // columns 1 and 2. A frame 2 wide samples texels 0 and 3: 10 and 40.
    const std::vector<uint8_t> narrow_ground = fill(4, 1, ground_texel);
    const Drawn at_one = draw_on("wide", 0, frame, narrow_ground, 4, 1, {2, 0}, true, &lookup, 1);
    constexpr uint8_t stored_one[] = {
        1,
        2,
        3,
        255,
        10,
        0,
        0,
        255,
        40,
        0,
        0,
        255,
        1,
        2,
        3,
        255,
    };
    OA_CHECK(at_one.drew);
    OA_CHECK(same_bytes(at_one.pixels.data(), stored_one, sizeof stored_one));

    // Scale 2. The box is 4 by 2. Place (3, 0) puts its top-left at column
    // 1, inside a 6 by 2 canvas. The picture is the frame's size times the
    // scale, so the canvas holds 10, 20, 30, 40 and the pixel either side
    // stays the ground.
    const std::vector<uint8_t> wide_ground = fill(6, 2, ground_texel);
    const Drawn at_two = draw_on("wide", 0, frame, wide_ground, 6, 2, {3, 0}, true, &lookup, 2);
    constexpr uint8_t stored_two[] = {
        1, 2, 3, 255, 10, 0, 0, 255, 20, 0, 0, 255, 30, 0, 0, 255, 40, 0, 0, 255, 1, 2, 3, 255,
        1, 2, 3, 255, 10, 0, 0, 255, 20, 0, 0, 255, 30, 0, 0, 255, 40, 0, 0, 255, 1, 2, 3, 255,
    };
    OA_CHECK(at_two.drew);
    OA_CHECK(same_bytes(at_two.pixels.data(), stored_two, sizeof stored_two));

    // Scale 0 and scale 5 draw nothing and leave the canvas.
    const Drawn at_zero = draw_on("wide", 0, frame, narrow_ground, 4, 1, {2, 0}, true, &lookup, 0);
    OA_CHECK(!at_zero.drew);
    OA_CHECK(same_bytes(at_zero.pixels.data(), narrow_ground.data(), narrow_ground.size()));
    const Drawn at_five = draw_on("wide", 0, frame, narrow_ground, 4, 1, {2, 0}, true, &lookup, 5);
    OA_CHECK(!at_five.drew);
    OA_CHECK(same_bytes(at_five.pixels.data(), narrow_ground.data(), narrow_ground.size()));

    // Scale 2, place (3, 0) on a canvas 4 wide: the box hangs off the right.
    // Columns 1 to 3 are 10, 20, 30. Texel 40 is clipped. Column 0 stays.
    const std::vector<uint8_t> clipped_ground = fill(4, 2, ground_texel);
    const Drawn clipped = draw_on("wide", 0, frame, clipped_ground, 4, 2, {3, 0}, true, &lookup, 2);
    constexpr uint8_t stored_clipped[] = {
        1, 2, 3, 255, 10, 0, 0, 255, 20, 0, 0, 255, 30, 0, 0, 255,
        1, 2, 3, 255, 10, 0, 0, 255, 20, 0, 0, 255, 30, 0, 0, 255,
    };
    OA_CHECK(clipped.drew);
    OA_CHECK(same_bytes(clipped.pixels.data(), stored_clipped, sizeof stored_clipped));

    // The palette frame at scale 2. Each covered index is a 2 by 2 block.
    // The feature is 4 by 2 with origin (1, 1). Place (2, 2) on an 8 by 4
    // canvas puts the box on the whole canvas. The second row's first pixel
    // is uncovered, so its block stays the ground.
    const oa::formats::gaf::RenderedFrame feature = feature_frame();
    const std::vector<uint8_t> palette_ground = fill(8, 4, ground);
    const Drawn blocks =
        draw_on("tree1", 0, feature, palette_ground, 8, 4, {2, 2}, false, nullptr, 2);
    constexpr uint8_t stored_blocks[] = {
        8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255,
        8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255,
        8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255, 8,  16, 24, 255,
        8,  16, 24, 255, 10, 20, 30, 255, 10, 20, 30, 255, 40, 0,  0,  255, 40, 0,  0,  255,
        40, 0,  0,  255, 40, 0,  0,  255, 40, 0,  0,  255, 40, 0,  0,  255, 10, 20, 30, 255,
        10, 20, 30, 255, 40, 0,  0,  255, 40, 0,  0,  255, 40, 0,  0,  255, 40, 0,  0,  255,
        40, 0,  0,  255, 40, 0,  0,  255,
    };
    OA_CHECK(blocks.drew);
    OA_CHECK(same_bytes(blocks.pixels.data(), stored_blocks, sizeof stored_blocks));
}

/// Literal bytes over a canvas that is not opaque, including white of alpha
/// 1 over white of alpha 100.
void test_translucent_canvas() {
    oa::formats::gaf::RenderedFrame frame;
    frame.width = 4;
    frame.height = 1;
    frame.pixels = {1, 1, 1, 1};
    frame.coverage = {1, 1, 1, 1};
    constexpr uint8_t picture[] = {
        255,
        255,
        255,
        1,
        200,
        0,
        0,
        200,
        0,
        0,
        0,
        0,
        255,
        128,
        0,
        255,
    };
    constexpr uint8_t background_bytes[] = {
        255,
        255,
        255,
        100,
        50,
        0,
        0,
        50,
        9,
        8,
        7,
        40,
        0,
        0,
        0,
        0,
    };
    // den = 1 * 255 + 100 * 254 = 25655, so white stays 255 and alpha is 100.
    // Red 200 over red 50 is (192, 0, 0, 210). Alpha 0 leaves (9, 8, 7, 40).
    // Opaque orange over an empty pixel is the orange.
    constexpr uint8_t stored[] = {
        255,
        255,
        255,
        100,
        192,
        0,
        0,
        210,
        9,
        8,
        7,
        40,
        255,
        128,
        0,
        255,
    };
    materials::Lookup lookup;
    install_rgba(lookup, "flash", 0, picture, 4, 1);
    const std::vector<uint8_t> background(
        background_bytes, background_bytes + sizeof background_bytes
    );
    const Drawn drawn = draw_on("flash", 0, frame, background, 4, 1, {0, 0}, true, &lookup);
    OA_CHECK(drawn.drew);
    OA_CHECK(same_bytes(drawn.pixels.data(), stored, sizeof stored));
}

/// One colour pair across every source alpha and every canvas alpha.
///
/// @param source_colour the source red, green and blue
/// @param canvas_colour the canvas red, green and blue
/// @param white_exact white over white must stay 255 wherever it is written
/// @return 0 when every pixel is within 1 of the 64-bit formula, else a
///     pixel index starting at 1
uint32_t blend_mismatch(uint8_t source_colour, uint8_t canvas_colour, bool white_exact) {
    constexpr uint32_t width = 255;
    constexpr uint32_t height = 256;
    std::vector<uint8_t> picture(std::size_t{width} * height * gw::texel_bytes);
    std::vector<uint8_t> canvas_bytes(picture.size());
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t* texel = picture.data() + (std::size_t{y} * width + x) * gw::texel_bytes;
            texel[0] = source_colour;
            texel[1] = source_colour;
            texel[2] = source_colour;
            texel[3] = static_cast<uint8_t>(x + 1u);
            uint8_t* pixel = canvas_bytes.data() + (std::size_t{y} * width + x) * gw::texel_bytes;
            pixel[0] = canvas_colour;
            pixel[1] = canvas_colour;
            pixel[2] = canvas_colour;
            pixel[3] = static_cast<uint8_t>(y);
        }
    }
    oa::formats::gaf::RenderedFrame frame;
    frame.width = static_cast<uint16_t>(width);
    frame.height = static_cast<uint16_t>(height);
    materials::Lookup lookup;
    install_rgba(lookup, "blend", 0, picture.data(), width, height);
    gw::SpriteSource source;
    source.name = "blend";
    source.palette_frame = &frame;
    gw::SpriteCanvas canvas{width, height, {canvas_bytes.data(), canvas_bytes.size()}};
    if (!gw::draw_sprite_frame(source, {0, 0}, canvas, game_palette(), 1.F, true, &lookup, 1))
        return 1;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const uint64_t source_alpha = static_cast<uint64_t>(x) + 1u;
            const uint64_t canvas_alpha = y;
            const uint64_t inverse = 255u - source_alpha;
            const uint64_t den = source_alpha * 255u + canvas_alpha * inverse;
            const uint64_t expect_alpha = den / 255u;
            const uint64_t expect_colour =
                (static_cast<uint64_t>(source_colour) * source_alpha * 255u +
                 static_cast<uint64_t>(canvas_colour) * canvas_alpha * inverse) /
                den;
            const uint8_t* pixel =
                canvas_bytes.data() + (std::size_t{y} * width + x) * gw::texel_bytes;
            for (int channel = 0; channel < 3; ++channel) {
                const int delta =
                    static_cast<int>(pixel[channel]) - static_cast<int>(expect_colour);
                if (delta > 1 || delta < -1)
                    return y * width + x + 1u;
            }
            const int alpha_delta = static_cast<int>(pixel[3]) - static_cast<int>(expect_alpha);
            if (alpha_delta > 1 || alpha_delta < -1)
                return y * width + x + 1u;
            if (white_exact && pixel[3] != 0 &&
                (pixel[0] != 255 || pixel[1] != 255 || pixel[2] != 255))
                return y * width + x + 1u;
        }
    }
    return 0;
}

/// White over white, 200 over 50, 0 over 255 and 255 over 0, every alpha.
void test_blend_range() {
    OA_CHECK(blend_mismatch(255, 255, true) == 0);
    OA_CHECK(blend_mismatch(200, 50, false) == 0);
    OA_CHECK(blend_mismatch(0, 255, false) == 0);
    OA_CHECK(blend_mismatch(255, 0, false) == 0);
}

/// A frame with a size and a hotspot and no samples: a Kingdoms 16-bit
/// frame has nothing for the palette fall-back to read.
void test_sixteen_bit_frame() {
    oa::formats::gaf::RenderedFrame bare;
    bare.width = 4;
    bare.height = 2;
    bare.origin_x = 1;
    bare.origin_y = 1;
    const std::vector<uint8_t> feature_ground = fill(feature_width, feature_height, ground);
    const gw::SpritePlace place{2, 2};
    materials::Lookup lookup;
    install_rgba(lookup, "tree1", 0, feature_picture, 4, 2);
    const Drawn replaced = draw_on(
        "tree1", 0, bare, feature_ground, feature_width, feature_height, place, true, &lookup
    );
    OA_CHECK(replaced.drew);
    OA_CHECK(same_bytes(replaced.pixels.data(), stored_feature, sizeof stored_feature));

    const Drawn plain = draw_on(
        "tree1", 0, bare, feature_ground, feature_width, feature_height, place, false, &lookup
    );
    OA_CHECK(!plain.drew);
    OA_CHECK(same_bytes(plain.pixels.data(), feature_ground.data(), feature_ground.size()));
}

/// A team picture is not used. A frame past 255 takes the unframed picture,
/// or the palette frame when there is none.
void test_team_and_unnamed_frame() {
    const oa::formats::gaf::RenderedFrame feature = feature_frame();
    const std::vector<uint8_t> feature_ground = fill(feature_width, feature_height, ground);
    const gw::SpritePlace place{2, 2};

    materials::Lookup teamed;
    materials::TextureAsset asset;
    asset.name = "tree1";
    asset.frame = 0;
    asset.team = 0;
    asset.picture = {4, 2, {feature_picture, sizeof feature_picture}};
    OA_CHECK(teamed.install(asset).status == materials::InstallStatus::installed);
    const Drawn by_team = draw_on(
        "tree1", 0, feature, feature_ground, feature_width, feature_height, place, true, &teamed
    );
    OA_CHECK(by_team.drew);
    OA_CHECK(same_bytes(by_team.pixels.data(), stored_palette, sizeof stored_palette));

    materials::Lookup high;
    install_rgba(high, "tree1", -1, feature_picture, 4, 2);
    const Drawn past = draw_on(
        "tree1", 256, feature, feature_ground, feature_width, feature_height, place, true, &high
    );
    OA_CHECK(past.drew);
    OA_CHECK(same_bytes(past.pixels.data(), stored_feature, sizeof stored_feature));

    materials::Lookup none;
    const Drawn palette_only = draw_on(
        "tree1", 256, feature, feature_ground, feature_width, feature_height, place, true, &none
    );
    OA_CHECK(palette_only.drew);
    OA_CHECK(same_bytes(palette_only.pixels.data(), stored_palette, sizeof stored_palette));
}

} // namespace

int main() {
    test_stored_frames();
    test_frame_timing();
    test_sampling_and_refusal();
    test_anchored_scale();
    test_translucent_canvas();
    test_blend_range();
    test_sixteen_bit_frame();
    test_team_and_unnamed_frame();
    return oa::test::check_exit_status();
}
