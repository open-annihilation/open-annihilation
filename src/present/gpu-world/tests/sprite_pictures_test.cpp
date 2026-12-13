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

gw::SpriteFrame draw_on(
    std::string_view name,
    int32_t frame_index,
    const oa::formats::gaf::RenderedFrame& palette_frame,
    const std::vector<uint8_t>& background,
    uint32_t width,
    uint32_t height,
    gw::SpritePlace place,
    bool replacements,
    const materials::Lookup* lookup
) {
    gw::SpriteSource source;
    source.name = name;
    source.frame = frame_index;
    source.palette_frame = &palette_frame;
    gw::SpriteCanvas canvas;
    canvas.width = width;
    canvas.height = height;
    canvas.pixels = {background.data(), background.size()};
    return gw::draw_sprite_frame(source, place, canvas, game_palette(), 1.F, replacements, lookup);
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

    const gw::SpriteFrame ignored = draw_on(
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
    OA_CHECK(ignored.pixels.size() == sizeof stored_palette);
    OA_CHECK(same_bytes(ignored.pixels.data(), stored_palette, sizeof stored_palette));
    OA_CHECK(!gw::sprite_picture("tree1", 0, false, &lookup).enhanced);

    const gw::SpriteFrame drawn_feature = draw_on(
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
    OA_CHECK(drawn_feature.width == feature_width && drawn_feature.height == feature_height);
    OA_CHECK(drawn_feature.pixels.size() == sizeof stored_feature);
    OA_CHECK(same_bytes(drawn_feature.pixels.data(), stored_feature, sizeof stored_feature));

    const gw::SpriteFrame drawn_explosion =
        draw_on("Explode1", 0, explosion, explosion_ground, 5, 3, explosion_place, true, &lookup);
    OA_CHECK(drawn_explosion.width == 5 && drawn_explosion.height == 3);
    OA_CHECK(drawn_explosion.pixels.size() == sizeof stored_explosion);
    OA_CHECK(same_bytes(drawn_explosion.pixels.data(), stored_explosion, sizeof stored_explosion));

    OA_CHECK(lookup.remove_texture("tree1"));
    const gw::SpriteFrame restored = draw_on(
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
    const gw::SpriteFrame first = shown(cursor.frame_index);
    OA_CHECK(same_bytes(first.pixels.data(), stored_feature, sizeof stored_feature));

    for (uint16_t tick = 1; tick < first_duration; ++tick) {
        OA_CHECK(!anim::tick(cursor));
        OA_CHECK(cursor.frame_index == 0);
        const gw::SpriteFrame held = shown(cursor.frame_index);
        OA_CHECK(same_bytes(held.pixels.data(), stored_feature, sizeof stored_feature));
    }
    OA_CHECK(anim::tick(cursor));
    OA_CHECK(cursor.frame_index == 1);
    OA_CHECK(anim::frame_duration(cursor) == second_duration);
    const gw::SpriteFrame second = shown(cursor.frame_index);
    OA_CHECK(same_bytes(second.pixels.data(), stored_second, sizeof stored_second));

    for (uint16_t tick = 1; tick < second_duration; ++tick) {
        OA_CHECK(!anim::tick(cursor));
        OA_CHECK(cursor.frame_index == 1);
        const gw::SpriteFrame held = shown(cursor.frame_index);
        OA_CHECK(same_bytes(held.pixels.data(), stored_second, sizeof stored_second));
    }
    OA_CHECK(anim::tick(cursor));
    OA_CHECK(cursor.frame_index == 0);
    const gw::SpriteFrame wrapped = shown(cursor.frame_index);
    OA_CHECK(same_bytes(wrapped.pixels.data(), stored_feature, sizeof stored_feature));

    // A frame with no exact picture takes the unframed one.
    materials::Lookup unframed;
    install_rgba(unframed, "tree1", -1, feature_picture, 4, 2);
    const gw::SpriteFrame any_frame = draw_on(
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
    const gw::SpriteFrame sampled =
        draw_on("smoke", 0, narrow, background, 4, 1, {0, 0}, true, &lookup);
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
    OA_CHECK(sampled.pixels.size() == sizeof stored_sample);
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
    const gw::SpriteFrame not_colour =
        draw_on("smoke", 1, narrow, background, 4, 1, {0, 0}, true, &lookup);
    constexpr uint8_t stored_index[] = {
        8, 16, 24, 255, 8, 16, 24, 255, 8, 16, 24, 255, 8, 16, 24, 255
    };
    OA_CHECK(same_bytes(not_colour.pixels.data(), stored_index, sizeof stored_index));

    const gw::SpriteFrame no_lookup =
        draw_on("smoke", 0, narrow, background, 4, 1, {0, 0}, true, nullptr);
    OA_CHECK(same_bytes(no_lookup.pixels.data(), stored_index, sizeof stored_index));

    std::vector<uint8_t> short_canvas = background;
    short_canvas.pop_back();
    gw::SpriteSource sprite;
    sprite.name = "smoke";
    sprite.frame = 0;
    sprite.palette_frame = &narrow;
    gw::SpriteCanvas canvas{4, 1, {short_canvas.data(), short_canvas.size()}};
    const gw::SpriteFrame refused =
        gw::draw_sprite_frame(sprite, {0, 0}, canvas, game_palette(), 1.F, true, &lookup);
    OA_CHECK(refused.pixels.empty());

    sprite.palette_frame = nullptr;
    canvas.pixels = {background.data(), background.size()};
    const gw::SpriteFrame missing =
        gw::draw_sprite_frame(sprite, {0, 0}, canvas, game_palette(), 1.F, true, &lookup);
    OA_CHECK(missing.pixels.empty());

    narrow.coverage.clear();
    const gw::SpriteFrame malformed =
        draw_on("smoke", 1, narrow, background, 4, 1, {0, 0}, true, &lookup);
    OA_CHECK(malformed.pixels.empty());
}

} // namespace

int main() {
    test_stored_frames();
    test_frame_timing();
    test_sampling_and_refusal();
    return oa::test::check_exit_status();
}
