// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Full 3D frame packs an installed face into the card's model pages.
#include "live_scene_test_inputs.hpp"
#include "renderer_live_scene.hpp"

#include "oa/formats/gaf.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/model/model_library.hpp"
#include "oa/present/renderer.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/surface.hpp"
#include "oa/sim/model_runtime/instance.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace live = oa::app::renderer_live_scene;
namespace models = oa::formats::objects3d;
namespace drawing = oa::present::model;
namespace materials = oa::present::materials;
namespace gpu = oa::present::gpu_world;
namespace scenes = oa::present::scene;

constexpr int32_t kFixed = models::kThreeDoUnitsPerWorldUnit;
constexpr uint8_t kFallback = 9;

struct Claims {
    Claims() {
        oa::present::renderer::Hooks hooks;
        hooks.capabilities = [](void*) {
            oa::present::renderer::Capabilities claims;
            claims.programmable_materials = true;
            claims.uses_card = true;
            claims.draws_on_card = true;
            claims.turned_view = true;
            claims.turned_on_card = true;
            return claims;
        };
        oa::present::renderer::engine_session().add(oa::present::renderer::Path::live, hooks);
    }

    ~Claims() {
        gpu::bind_drawing_replacements(nullptr);
        oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
    }
};

struct Stage {
    oa::formats::tnt::Map map{};
    oa::PaletteBytes palette{};
    oa::app::WorldDrawList draws{};
    std::array<uint16_t, 1> coverage{1};
    std::array<uint16_t, 1> mapped{1};
    live::TestInputs inputs{};
    live::Scene scene{};
    std::string error{};
    std::shared_ptr<models::Model> source{std::make_shared<models::Model>()};
    drawing::PreparedModel prepared{};
    oa::sim::model_runtime::Instance instance{};
    oa::Unit unit{};
    std::vector<uint8_t> indices{kFallback};
    drawing::TextureSequence frames{};
    oa::formats::gaf::Sequence sequence{};
    materials::Lookup lookup{};

    Stage() {
        constexpr int32_t tile = 32;
        map.attribute_width = 2;
        map.attribute_height = 2;
        map.tile_width = 1;
        map.tile_height = 1;
        map.tile_count = 1;
        map.tile_indices = {0};
        map.attributes.resize(4);
        map.tile_palette_indices.assign(static_cast<std::size_t>(tile * tile), 1);
        palette[1 * oa::palette_entry_bytes] = 120;
        palette[1 * oa::palette_entry_bytes + 1] = 60;
        palette[1 * oa::palette_entry_bytes + 2] = 30;
        palette[kFallback * oa::palette_entry_bytes] = 17;
        palette[kFallback * oa::palette_entry_bytes + 1] = 19;
        palette[kFallback * oa::palette_entry_bytes + 2] = 23;
        inputs.map = &map;
        inputs.palette = &palette;
        inputs.draws = &draws;
        inputs.sight.coverage = coverage;
        inputs.sight.player_bits = mapped;
        inputs.sight.width = 1;
        inputs.sight.height = 1;
        inputs.sight.mapped_bits = 1;
        inputs.sight.line_of_sight = false;
        inputs.sight.mapping = false;
        inputs.right = tile;
        inputs.bottom = tile;
        inputs.clip_width = 128;
        inputs.clip_height = 128;
        inputs.view_direction = {0.25F, 1, 0.5F};
        inputs.clip_projection = {1, 0, 0.1F, 0, 0, -0.5F, 1, 0, 0, 1, 0.5F, 0};
        inputs.models_on_card = true;
        frames.frames.resize(3);
        for (oa::Sprite& sprite : frames.frames) {
            sprite.width = 1;
            sprite.height = 1;
            sprite.encoding = OA_SPRITE_RAW;
            sprite.data = indices.data();
        }
        source->objects.resize(1);
        source->objects[0].vertices = {
            {0, 0, 0}, {4 * kFixed, 0, 0}, {4 * kFixed, 0, 4 * kFixed}, {0, 0, 4 * kFixed}
        };
        prepared.objects.resize(1);
    }
};

void add_face(
    Stage& stage,
    std::string name,
    uint32_t flags,
    bool use_frame,
    uint16_t frame_index,
    std::size_t frame_slot = 0
) {
    auto& object = stage.source->objects[0];
    const auto index = static_cast<uint16_t>(object.primitives.size());
    object.primitives.emplace_back();
    object.primitives.back().vertex_indices = {0, 1, 2, 3};
    object.primitives.back().texture_name = std::move(name);
    drawing::PreparedPrimitive primitive;
    primitive.source_index = index;
    primitive.flags = flags;
    primitive.frame = use_frame ? &stage.frames.frames.at(frame_slot) : nullptr;
    primitive.texture = &stage.frames;
    primitive.cursor.sequence = &stage.sequence;
    primitive.cursor.frame_index = frame_index;
    stage.prepared.objects[0].primitives.push_back(primitive);
}

void prepare(Stage& stage) {
    stage.instance = oa::sim::model_runtime::make_instance(stage.source);
    stage.instance.rebuild_transforms({});
    stage.unit.id = 7;
    stage.unit.position = {16 * kFixed, 0, 16 * kFixed};
    stage.draws.models.resize(1);
    auto& draw = stage.draws.models[0];
    draw = {};
    draw.model.unit = &stage.unit;
    draw.model.instance = &stage.instance;
    draw.model.prepared = &stage.prepared;
    draw.plan.linked.drawn = true;
}

bool build(Stage& stage) {
    prepare(stage);
    stage.scene = {};
    const bool built = live::build(stage.inputs, stage.scene, stage.error);
    if (!built)
        std::fprintf(stderr, "card picture: %s\n", stage.error.c_str());
    return built;
}

/// Packs another frame into the atlas the last build left, so a second sun
/// cannot reuse the rectangle the first sun placed.
bool build_kept(Stage& stage) {
    const bool built = live::build(stage.inputs, stage.scene, stage.error);
    if (!built)
        std::fprintf(stderr, "card picture: %s\n", stage.error.c_str());
    return built;
}

struct Found {
    uint32_t x{};
    uint32_t y{};
};

std::optional<Found> find_texel(const live::Scene& scene, const uint8_t rgba[4]) {
    const uint32_t width = scene.texture_width;
    if (width == 0 ||
        scene.texture_rgba.size() < static_cast<std::size_t>(width) * scene.texture_height * 4)
        return std::nullopt;
    for (uint32_t y = 0; y < scene.texture_height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const uint8_t* pixel =
                scene.texture_rgba.data() + (static_cast<std::size_t>(y) * width + x) * 4;
            if (std::memcmp(pixel, rgba, 4) == 0)
                return Found{x, y};
        }
    }
    return std::nullopt;
}

bool install(
    Stage& stage,
    std::string name,
    int32_t frame,
    const std::vector<uint8_t>& rgba,
    uint32_t width,
    uint32_t height
) {
    materials::TextureAsset asset;
    asset.name = std::move(name);
    asset.picture.width = width;
    asset.picture.height = height;
    asset.picture.pixels = rgba;
    asset.frame = frame;
    return stage.lookup.install(asset).status == materials::InstallStatus::installed;
}

std::vector<uint8_t>
solid(uint32_t width, uint32_t height, uint8_t red, uint8_t green, uint8_t blue) {
    std::vector<uint8_t> rgba(static_cast<std::size_t>(width) * height * 4);
    for (std::size_t i = 0; i < static_cast<std::size_t>(width) * height; ++i) {
        rgba[i * 4] = red;
        rgba[i * 4 + 1] = green;
        rgba[i * 4 + 2] = blue;
        rgba[i * 4 + 3] = 255;
    }
    return rgba;
}

/// The installed picture's texels are the card's, at its own width and height.
/// A team face keeps the palette frame. A missing frame is marked absent.
void check_one_face() {
    const Claims claims;
    Stage stage;
    // Two columns and three rows, each texel its own colour, so a swapped
    // width, a short copy, or the wrong stride cannot still match.
    const std::vector<uint8_t> picture = {
        210, 5,  40, 255, 211, 6,  41, 255, 220, 15, 50, 255,
        221, 16, 51, 255, 230, 25, 60, 255, 231, 26, 61, 255,
    };
    OA_CHECK(install(stage, "panel", 0, picture, 2, 3));
    OA_CHECK(install(stage, "panel", 1, solid(2, 3, 1, 2, 3), 2, 3));
    gpu::bind_drawing_replacements(&stage.lookup);
    add_face(stage, "panel", 0, true, 0);
    OA_CHECK(build(stage));
    const uint8_t first[4] = {210, 5, 40, 255};
    const uint8_t across_pixel[4] = {211, 6, 41, 255};
    const uint8_t below[4] = {220, 15, 50, 255};
    const uint8_t third[4] = {230, 25, 60, 255};
    const auto at = find_texel(stage.scene, first);
    OA_CHECK(at.has_value());
    if (at) {
        const auto texel = [&](uint32_t x, uint32_t y) {
            return stage.scene.texture_rgba.data() +
                   (static_cast<std::size_t>(y) * stage.scene.texture_width + x) * 4;
        };
        OA_CHECK(std::memcmp(texel(at->x + 1, at->y), across_pixel, 4) == 0);
        OA_CHECK(std::memcmp(texel(at->x, at->y + 1), below, 4) == 0);
        OA_CHECK(std::memcmp(texel(at->x, at->y + 2), third, 4) == 0);
    }
    OA_CHECK(stage.scene.atlas_update.end_row > stage.scene.atlas_update.first_row);
    // The picture is wider and taller than one texel, so its corners sit on
    // the left of the first and last texel. A one-texel picture stays centred.
    const auto slot =
        std::find(stage.scene.cards.slot_states.begin(), stage.scene.cards.slot_states.end(), 1);
    OA_CHECK(slot != stage.scene.cards.slot_states.end());
    if (slot != stage.scene.cards.slot_states.end() && at) {
        const auto index =
            static_cast<std::size_t>(std::distance(stage.scene.cards.slot_states.begin(), slot));
        const float* place = stage.scene.cards.textures.data() + index * 4;
        const float width = static_cast<float>(stage.scene.texture_width);
        const float height = static_cast<float>(stage.scene.texture_height);
        OA_CHECK(place[0] == static_cast<float>(at->x) / width);
        OA_CHECK(place[1] == static_cast<float>(at->y) / height);
        OA_CHECK(place[2] == static_cast<float>(at->x + 1) / width);
        OA_CHECK(place[3] == static_cast<float>(at->y + 2) / height);
    }

    Stage team;
    OA_CHECK(install(team, "panel", -1, picture, 2, 3));
    gpu::bind_drawing_replacements(&team.lookup);
    add_face(team, "panel", drawing::primitive_animated | drawing::primitive_team, true, 0);
    OA_CHECK(build(team));
    OA_CHECK(!find_texel(team.scene, first));
    const uint8_t palette[4] = {17, 19, 23, 255};
    OA_CHECK(find_texel(team.scene, palette).has_value());

    Stage missing;
    add_face(missing, "absent", 0, false, 0);
    OA_CHECK(build(missing));
    OA_CHECK(
        std::find(
            missing.scene.cards.slot_states.begin(), missing.scene.cards.slot_states.end(), 2
        ) != missing.scene.cards.slot_states.end()
    );
    OA_CHECK(
        std::find(
            missing.scene.cards.slot_states.begin(), missing.scene.cards.slot_states.end(), 3
        ) == missing.scene.cards.slot_states.end()
    );
}

/// A fixed face asks for frame 0. A running face asks for its cursor frame.
/// The first frame of an animated face does not.
void check_which_frame() {
    const Claims claims;
    const std::vector<uint8_t> frame0 = solid(1, 1, 40, 10, 10);
    const std::vector<uint8_t> frame1 = solid(1, 1, 50, 10, 10);
    const std::vector<uint8_t> frame2 = solid(1, 1, 60, 10, 10);
    const uint8_t zero[4] = {40, 10, 10, 255};
    const uint8_t one[4] = {50, 10, 10, 255};
    const uint8_t two[4] = {60, 10, 10, 255};

    Stage fixed_face;
    OA_CHECK(install(fixed_face, "panel", 0, frame0, 1, 1));
    OA_CHECK(install(fixed_face, "panel", 1, frame1, 1, 1));
    gpu::bind_drawing_replacements(&fixed_face.lookup);
    add_face(fixed_face, "panel", 0, true, 2);
    OA_CHECK(build(fixed_face));
    const auto fixed_at = find_texel(fixed_face.scene, zero);
    OA_CHECK(fixed_at.has_value());
    OA_CHECK(!find_texel(fixed_face.scene, one));
    if (fixed_at) {
        const auto fixed_slot = std::find(
            fixed_face.scene.cards.slot_states.begin(), fixed_face.scene.cards.slot_states.end(), 1
        );
        OA_CHECK(fixed_slot != fixed_face.scene.cards.slot_states.end());
        if (fixed_slot != fixed_face.scene.cards.slot_states.end()) {
            const auto index = static_cast<std::size_t>(
                std::distance(fixed_face.scene.cards.slot_states.begin(), fixed_slot)
            );
            const float* place = fixed_face.scene.cards.textures.data() + index * 4;
            const float u = (static_cast<float>(fixed_at->x) + 0.5F) /
                            static_cast<float>(fixed_face.scene.texture_width);
            const float v = (static_cast<float>(fixed_at->y) + 0.5F) /
                            static_cast<float>(fixed_face.scene.texture_height);
            OA_CHECK(place[0] == u && place[1] == v);
            OA_CHECK(place[2] == u && place[3] == v);
        }
    }

    Stage running;
    OA_CHECK(install(running, "panel", 0, frame0, 1, 1));
    OA_CHECK(install(running, "panel", 2, frame2, 1, 1));
    gpu::bind_drawing_replacements(&running.lookup);
    add_face(running, "panel", drawing::primitive_animated, true, 2);
    OA_CHECK(build(running));
    OA_CHECK(find_texel(running.scene, two).has_value());
    OA_CHECK(!find_texel(running.scene, zero));
}

/// Two names hold one column of the same texels. The second face uses the
/// rectangle the first face packed, including when that column is one texel wide.
void check_one_column_twice() {
    const Claims claims;
    const std::vector<uint8_t> column = solid(1, 1, 70, 20, 20);
    Stage stage;
    OA_CHECK(install(stage, "panel", 0, column, 1, 1));
    OA_CHECK(install(stage, "skirt", 0, column, 1, 1));
    gpu::bind_drawing_replacements(&stage.lookup);
    add_face(stage, "panel", 0, true, 0, 0);
    add_face(stage, "skirt", 0, true, 0, 1);
    OA_CHECK(build(stage));
    const uint8_t painted[4] = {70, 20, 20, 255};
    const auto at = find_texel(stage.scene, painted);
    OA_CHECK(at.has_value());
    OA_CHECK(stage.scene.installed_faces.size() == 1);
    if (stage.scene.installed_faces.size() == 1)
        OA_CHECK(stage.scene.installed_faces.begin()->second.width == 1);
    int on_column = 0;
    if (at && stage.scene.cards.textures.size() >= stage.scene.cards.slot_states.size() * 4) {
        const float u =
            (static_cast<float>(at->x) + 0.5F) / static_cast<float>(stage.scene.texture_width);
        const float v =
            (static_cast<float>(at->y) + 0.5F) / static_cast<float>(stage.scene.texture_height);
        for (std::size_t index = 0; index < stage.scene.cards.slot_states.size(); ++index) {
            if (stage.scene.cards.slot_states[index] != 1)
                continue;
            const float* place = stage.scene.cards.textures.data() + index * 4;
            if (place[0] == u && place[1] == v && place[2] == u && place[3] == v)
                ++on_column;
        }
    }
    OA_CHECK(on_column == 2);
    OA_CHECK(stage.scene.passes.models.materials_packed == 1);
}

/// The first frame is the piece drawn unlit, with no model image.
void check_the_first_frame() {
    const Claims claims;
    Stage stage;
    const std::vector<uint8_t> frame0 = solid(1, 1, 40, 10, 10);
    const std::vector<uint8_t> frame2 = solid(1, 1, 60, 10, 10);
    OA_CHECK(install(stage, "panel", 0, frame0, 1, 1));
    OA_CHECK(install(stage, "panel", 2, frame2, 1, 1));
    gpu::bind_drawing_replacements(&stage.lookup);
    add_face(stage, "panel", drawing::primitive_animated, true, 2);
    stage.instance = oa::sim::model_runtime::make_instance(stage.source);
    stage.instance.rebuild_transforms({});
    stage.unit.id = 7;
    stage.unit.position = {16 * kFixed, 0, 16 * kFixed};
    stage.draws.models.resize(1);
    auto& draw = stage.draws.models[0];
    draw.model.unit = &stage.unit;
    draw.model.instance = &stage.instance;
    draw.model.prepared = &stage.prepared;
    draw.plan.linked.drawn = true;
    draw.plan.linked.unlit = true;
    stage.scene = {};
    OA_CHECK(live::build(stage.inputs, stage.scene, stage.error));
    const uint8_t zero[4] = {40, 10, 10, 255};
    const uint8_t two[4] = {60, 10, 10, 255};
    OA_CHECK(find_texel(stage.scene, zero).has_value());
    OA_CHECK(!find_texel(stage.scene, two));
}

/// A face with no installed picture is the palette frame, and index 0 is opaque.
void check_the_palette_frame() {
    const Claims claims;
    Stage stage;
    stage.indices[0] = 0;
    stage.palette[0] = 17;
    stage.palette[1] = 19;
    stage.palette[2] = 23;
    add_face(stage, "", 0, true, 0);
    OA_CHECK(build(stage));
    const uint8_t pixel[4] = {17, 19, 23, 255};
    const auto at = find_texel(stage.scene, pixel);
    OA_CHECK(at.has_value());
    // The face's corners name that texel. A cleared rectangle would not.
    if (at) {
        const auto slot = std::find(
            stage.scene.cards.slot_states.begin(), stage.scene.cards.slot_states.end(), 1
        );
        OA_CHECK(slot != stage.scene.cards.slot_states.end());
        if (slot != stage.scene.cards.slot_states.end()) {
            const auto index = static_cast<std::size_t>(
                std::distance(stage.scene.cards.slot_states.begin(), slot)
            );
            const float* place = stage.scene.cards.textures.data() + index * 4;
            const float u =
                (static_cast<float>(at->x) + 0.5F) / static_cast<float>(stage.scene.texture_width);
            const float v =
                (static_cast<float>(at->y) + 0.5F) / static_cast<float>(stage.scene.texture_height);
            OA_CHECK(place[0] == u && place[1] == v);
            OA_CHECK(place[2] == u && place[3] == v);
        }
    }
}

/// A frame that is not raw indices is left unpacked.
void check_a_compressed_frame() {
    const Claims claims;
    Stage stage;
    stage.frames.frames[0].encoding = OA_SPRITE_ROW_RLE;
    add_face(stage, "panel", 0, true, 0);
    OA_CHECK(build(stage));
    const uint8_t palette[4] = {17, 19, 23, 255};
    OA_CHECK(!find_texel(stage.scene, palette));
    OA_CHECK(
        std::find(stage.scene.cards.slot_states.begin(), stage.scene.cards.slot_states.end(), 2) !=
        stage.scene.cards.slot_states.end()
    );
}

/// Two pictures of one size stay apart, and a second use of the first keeps its rectangle.
void check_two_pictures() {
    const Claims claims;
    Stage stage;
    const auto left = solid(2, 2, 4, 5, 6);
    const auto right = solid(2, 2, 7, 8, 9);
    OA_CHECK(install(stage, "left", 0, left, 2, 2));
    OA_CHECK(install(stage, "right", 0, right, 2, 2));
    gpu::bind_drawing_replacements(&stage.lookup);
    add_face(stage, "left", 0, true, 0, 0);
    add_face(stage, "right", 0, true, 0, 1);
    add_face(stage, "left", 0, true, 0, 2);
    OA_CHECK(build(stage));
    const uint8_t first[4] = {4, 5, 6, 255};
    const uint8_t second[4] = {7, 8, 9, 255};
    const auto at = find_texel(stage.scene, first);
    const auto beside = find_texel(stage.scene, second);
    OA_CHECK(at.has_value() && beside.has_value());
    if (!at || !beside)
        return;
    OA_CHECK(beside->x == at->x + 2);
    OA_CHECK(beside->y == at->y);
    std::vector<const float*> places;
    for (std::size_t index = 0; index < stage.scene.cards.slot_states.size(); ++index) {
        if (stage.scene.cards.slot_states[index] == 1)
            places.push_back(stage.scene.cards.textures.data() + index * 4);
    }
    OA_CHECK(places.size() == 3);
    if (places.size() != 3)
        return;
    OA_CHECK(places[0][0] == places[2][0] && places[0][1] == places[2][1]);
    OA_CHECK(places[0][2] == places[2][2] && places[0][3] == places[2][3]);
    const float across =
        static_cast<float>(beside->x) / static_cast<float>(stage.scene.texture_width);
    OA_CHECK(places[1][0] == across);
    // Two pictures, and the second use of the first is the rectangle already packed.
    OA_CHECK(stage.scene.passes.models.materials_packed == 2);
    OA_CHECK(stage.scene.installed_faces.size() == 2);
}

/// A picture that does not fit is packed once the atlas is emptied for the frame.
/// A rectangle left in the atlas from before that emptying is forgotten.
void check_an_emptied_atlas() {
    const Claims claims;
    Stage stage;
    const auto picture = solid(2, 2, 4, 5, 6);
    OA_CHECK(install(stage, "left", 0, picture, 2, 2));
    gpu::bind_drawing_replacements(&stage.lookup);
    add_face(stage, "left", 0, true, 0);
    prepare(stage);
    stage.scene.next_y = stage.scene.texture_height;
    stage.scene.installed_faces.emplace(1, live::AtlasRect{9, 9, 2, 2});
    const bool built = live::build(stage.inputs, stage.scene, stage.error);
    if (!built)
        std::fprintf(stderr, "emptied atlas: %s\n", stage.error.c_str());
    OA_CHECK(built);
    OA_CHECK(stage.scene.installed_faces.find(1) == stage.scene.installed_faces.end());
    const uint8_t pixel[4] = {4, 5, 6, 255};
    OA_CHECK(find_texel(stage.scene, pixel).has_value());
}

/// A picture wider than one terrain square, once the material rows are full and
/// the camera is moving, takes a spare block of those squares.
void check_a_spare_block() {
    const Claims claims;
    Stage stage;
    constexpr uint32_t square = 64;
    const auto picture = solid(square + 1, 1, 12, 13, 14);
    OA_CHECK(install(stage, "wide", 0, picture, square + 1, 1));
    gpu::bind_drawing_replacements(&stage.lookup);
    add_face(stage, "wide", 0, true, 0);
    prepare(stage);
    stage.scene.moving_packing = true;
    stage.scene.next_y = stage.scene.texture_height;
    auto& spare = stage.scene.spare_terrain_squares[0];
    spare.push_back({256, 128, square, square});
    spare.push_back({320, 128, square, square});
    for (uint32_t extra = 0; extra < 8; ++extra)
        spare.push_back({extra * square, 0, square, square});
    const bool built = live::build(stage.inputs, stage.scene, stage.error);
    if (!built)
        std::fprintf(stderr, "spare block: %s\n", stage.error.c_str());
    OA_CHECK(built);
    OA_CHECK(stage.scene.texture_width == 2048);
    const uint8_t pixel[4] = {12, 13, 14, 255};
    const auto at = find_texel(stage.scene, pixel);
    OA_CHECK(at.has_value());
    if (at)
        OA_CHECK(at->x == 256 && at->y == 128);
}

/// A picture as tall as the atlas, and one as wide, are packed into the model pages.
void check_the_atlas_height() {
    const Claims claims;
    Stage stage;
    const uint32_t edge = stage.scene.texture_height;
    const auto picture = solid(1, edge, 3, 4, 5);
    OA_CHECK(install(stage, "tall", 0, picture, 1, edge));
    gpu::bind_drawing_replacements(&stage.lookup);
    add_face(stage, "tall", 0, true, 0);
    OA_CHECK(build(stage));
    const uint8_t pixel[4] = {3, 4, 5, 255};
    OA_CHECK(find_texel(stage.scene, pixel).has_value());

    Stage across;
    const uint32_t wide = across.scene.texture_width;
    const auto row = solid(wide, 1, 6, 7, 8);
    OA_CHECK(install(across, "wide", 0, row, wide, 1));
    gpu::bind_drawing_replacements(&across.lookup);
    add_face(across, "wide", 0, true, 0);
    OA_CHECK(build(across));
    const uint8_t across_pixel[4] = {6, 7, 8, 255};
    OA_CHECK(find_texel(across.scene, across_pixel).has_value());
}

/// Three wide pictures wrap onto following rows, the second at column 0.
void check_the_rows() {
    const Claims claims;
    Stage stage;
    const auto wide = solid(2000, 6, 70, 1, 1);
    const auto next = solid(1500, 2, 80, 1, 1);
    const auto after = solid(1500, 2, 90, 1, 1);
    OA_CHECK(install(stage, "wide", 0, wide, 2000, 6));
    OA_CHECK(install(stage, "next", 0, next, 1500, 2));
    OA_CHECK(install(stage, "after", 0, after, 1500, 2));
    gpu::bind_drawing_replacements(&stage.lookup);
    add_face(stage, "wide", 0, true, 0, 0);
    add_face(stage, "next", 0, true, 0, 1);
    add_face(stage, "after", 0, true, 0, 2);
    OA_CHECK(build(stage));
    const uint8_t b[4] = {80, 1, 1, 255};
    const uint8_t c[4] = {90, 1, 1, 255};
    const auto second = find_texel(stage.scene, b);
    const auto third = find_texel(stage.scene, c);
    OA_CHECK(second.has_value() && third.has_value());
    if (second && third) {
        OA_CHECK(second->x == 0);
        OA_CHECK(third->x == 0);
        OA_CHECK(third->y == second->y + 2);
    }
    const uint8_t too_wide_pixel[4] = {11, 22, 33, 255};
    Stage refused;
    OA_CHECK(install(refused, "spill", 0, solid(2049, 1, 11, 22, 33), 2049, 1));
    gpu::bind_drawing_replacements(&refused.lookup);
    add_face(refused, "spill", 0, true, 0);
    OA_CHECK(build(refused));
    OA_CHECK(!find_texel(refused.scene, too_wide_pixel));
    const uint8_t palette[4] = {17, 19, 23, 255};
    OA_CHECK(find_texel(refused.scene, palette).has_value());

    // The ground's square takes the first 64 texels of the row. A picture that
    // fills the rest stays on that row, with its right edge on the atlas edge.
    Stage filled;
    constexpr uint32_t ground_square = 64;
    const uint32_t rest_width = filled.scene.texture_width - ground_square;
    const auto rest = solid(rest_width, 3, 21, 22, 23);
    OA_CHECK(install(filled, "rest", 0, rest, rest_width, 3));
    gpu::bind_drawing_replacements(&filled.lookup);
    add_face(filled, "rest", 0, true, 0);
    OA_CHECK(build(filled));
    const uint8_t rest_pixel[4] = {21, 22, 23, 255};
    const auto rest_at = find_texel(filled.scene, rest_pixel);
    OA_CHECK(rest_at.has_value());
    if (rest_at) {
        OA_CHECK(rest_at->x == ground_square);
        OA_CHECK(rest_at->y == 0);
    }
}

struct SunGuard {
    ~SunGuard() {
        materials::clear_draw_light();
        materials::bind_card_lookup(nullptr);
    }
};

/// A side sun darkens the installed face. An up sun on the same atlas places
/// the colour again, because the sun is part of the place's key. A normal
/// that faces the side sun brings the colour back. A map with no sun does not.
void check_a_lit_face() {
    const SunGuard guard;
    const Claims claims;
    const std::vector<uint8_t> picture = solid(1, 1, 255, 0, 0);
    const uint8_t shaded[4] = {40, 0, 0, 255};
    const uint8_t full[4] = {255, 0, 0, 255};

    Stage stage;
    OA_CHECK(install(stage, "panel", 0, picture, 1, 1));
    OA_CHECK(
        stage.lookup.install_sun("dry", 255, 128, 128).status == materials::InstallStatus::installed
    );
    OA_CHECK(
        stage.lookup.install_sun("sea", 128, 255, 128).status == materials::InstallStatus::installed
    );
    gpu::bind_drawing_replacements(&stage.lookup, "dry");
    add_face(stage, "panel", 0, true, 0);
    OA_CHECK(build(stage));
    OA_CHECK(find_texel(stage.scene, shaded).has_value());
    OA_CHECK(!find_texel(stage.scene, full).has_value());
    OA_CHECK(stage.scene.installed_faces.size() == 1);

    gpu::bind_drawing_replacements(&stage.lookup, "sea");
    OA_CHECK(build_kept(stage));
    OA_CHECK(find_texel(stage.scene, full).has_value());
    OA_CHECK(stage.scene.installed_faces.size() == 2);

    Stage faced;
    OA_CHECK(install(faced, "panel", 0, picture, 1, 1));
    const std::vector<uint8_t> facing_bytes{255, 128, 128, 255};
    materials::Picture normal;
    normal.width = 1;
    normal.height = 1;
    normal.pixels = facing_bytes;
    const materials::Picture absent;
    OA_CHECK(
        faced.lookup.install_surface("panel", normal, absent, absent, absent, 255, 0, 0).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        faced.lookup.install_sun("dry", 255, 128, 128).status == materials::InstallStatus::installed
    );
    gpu::bind_drawing_replacements(&faced.lookup, "dry");
    add_face(faced, "panel", 0, true, 0);
    OA_CHECK(build(faced));
    OA_CHECK(find_texel(faced.scene, full).has_value());
    OA_CHECK(!find_texel(faced.scene, shaded).has_value());

    Stage plain;
    OA_CHECK(install(plain, "panel", 0, picture, 1, 1));
    OA_CHECK(
        plain.lookup.install_sun("dry", 255, 128, 128).status == materials::InstallStatus::installed
    );
    gpu::bind_drawing_replacements(&plain.lookup, "none");
    add_face(plain, "panel", 0, true, 0);
    OA_CHECK(build(plain));
    OA_CHECK(find_texel(plain.scene, full).has_value());
    OA_CHECK(!find_texel(plain.scene, shaded).has_value());
}

/// A palette entry only a team's picture of a pack's part holds.
constexpr uint8_t kTeamShade = 2;

/// What the builder writes to the error stream while it lives.
struct Said {
    std::ostringstream text{};
    std::streambuf* before{std::cerr.rdbuf(text.rdbuf())};

    ~Said() { std::cerr.rdbuf(before); }
};

/// A stage whose one object is two triangles of the square, as a graphics
/// pack's model has them: the first shows the pack's own picture and the
/// second a part in its owner's colour, each corner at a coordinate of its
/// own. `dress` gives the faces those, as a match does when it readies the
/// model, and the frame is built from them.
struct PackStage {
    Stage stage{};
    /// Each corner's place on its picture, 16.16: the first triangle's from
    /// the top left to the top right and a quarter along the bottom, the
    /// second's from the top left to the bottom right and the bottom left.
    std::array<scenes::PicturePoint, 3> body_corners{{{0, 0}, {65536, 0}, {16384, 65536}}};
    std::array<scenes::PicturePoint, 3> team_corners{{{0, 0}, {65536, 65536}, {0, 65536}}};
    scenes::ColourPicture body{};
    /// A picture a team, two texels across; team 3's are entries 9 and 2.
    std::array<std::array<uint8_t, 2>, 10> team_indices{};
    std::array<scenes::FacePicture, 10> team_pictures{};
    /// The picture the game keeps of the unit and the unit's type, for a
    /// stage whose unit casts a shadow; null for none.
    drawing::ModelState* state{};
    const oa::UnitDef* type{};
    /// Draws into the scene the last frame left, as a match does.
    bool keeps_scene{};
    /// Gives the faces the pack's coordinates and pictures.
    bool dressed{true};
    /// The pictures of the faces after the second (add_faces), one a face.
    std::vector<scenes::ColourPicture> more{};

    PackStage() {
        // Nothing is culled, so both triangles are drawn whichever way they wind.
        stage.inputs.view_direction = {};
        auto& object = stage.source->objects[0];
        for (const std::array<uint16_t, 3>& corners :
             {std::array<uint16_t, 3>{0, 1, 2}, std::array<uint16_t, 3>{0, 2, 3}}) {
            drawing::PreparedPrimitive primitive;
            primitive.source_index = static_cast<uint16_t>(object.primitives.size());
            primitive.frame = &stage.frames.frames[0];
            primitive.texture = &stage.frames;
            object.primitives.emplace_back();
            object.primitives.back().vertex_indices.assign(corners.begin(), corners.end());
            // The game's own piece's texture, which every face of the pack's
            // piece still names.
            object.primitives.back().texture_name = "shipped";
            stage.prepared.objects[0].primitives.push_back(primitive);
        }
        for (std::size_t team = 0; team < team_pictures.size(); ++team) {
            team_indices[team] = {kFallback, kFallback};
            team_pictures[team] = {team_indices[team].data(), 2, 1};
        }
        team_indices[3] = {kFallback, kTeamShade};
        stage.palette[kTeamShade * oa::palette_entry_bytes] = 30;
        stage.palette[kTeamShade * oa::palette_entry_bytes + 1] = 200;
        stage.palette[kTeamShade * oa::palette_entry_bytes + 2] = 90;
    }

    /// Adds a triangle like the first for each of more pictures of the pack's.
    ///
    /// @param pictures the pictures, whose texels the caller keeps
    void add_faces(std::vector<scenes::ColourPicture> pictures) {
        auto& object = stage.source->objects[0];
        auto& primitives = stage.prepared.objects[0].primitives;
        for (std::size_t index = 0; index < pictures.size(); ++index) {
            drawing::PreparedPrimitive primitive = primitives[0];
            primitive.source_index = static_cast<uint16_t>(object.primitives.size());
            object.primitives.push_back(models::Primitive(object.primitives[0]));
            primitives.push_back(primitive);
        }
        more = std::move(pictures);
    }

    /// Builds the frame with the faces dressed.
    ///
    /// @param owner_team the team colour the unit wears
    /// @return true when the frame was built
    bool build(uint8_t owner_team = 3) {
        prepare(stage);
        if (state != nullptr) {
            auto& draw = stage.draws.models[0];
            draw.model.state = state;
            draw.model.def = type;
            draw.plan.model.from_image = true;
        }
        if (!keeps_scene)
            stage.scene = {};
        stage.inputs.team_colors[0] = owner_team;
        live::BoundTestInputs bound(stage.inputs);
        auto& faces = stage.prepared.objects[0].faces;
        if (faces.size() != 2 + more.size())
            return false;
        for (auto& face : faces) {
            face.picture = nullptr;
            face.cursor = nullptr;
            face.sequence = {};
            face.flags = 0;
            face.corners = {};
            face.colours = nullptr;
        }
        if (dressed) {
            faces[0].corners = body_corners;
            faces[0].colours = &body;
            faces[1].corners = team_corners;
            faces[1].sequence = team_pictures;
            faces[1].flags = scenes::face_animated | scenes::face_team;
            for (std::size_t index = 0; index < more.size(); ++index) {
                faces[2 + index].corners = body_corners;
                faces[2 + index].colours = &more[index];
            }
        }
        const bool built = live::build(bound.get(), stage.scene, stage.error);
        if (!built)
            std::fprintf(stderr, "card picture: %s\n", stage.error.c_str());
        return built;
    }

    /// The vertices the frame draws the unit with, in the order drawn.
    [[nodiscard]] std::span<const oa::app::renderer_live_gpu::Vertex> unit_vertices() const {
        for (const auto& range : stage.scene.unit_ranges)
            if (range.unit_id == stage.unit.id)
                return std::span(stage.scene.vertices)
                    .subspan(range.first_vertex, range.vertex_count);
        return {};
    }
};

/// Tells whether a vertex list holds a vertex at a corner of the square, so
/// many map pixels from the unit across and down, with an atlas place.
bool has_vertex(
    std::span<const oa::app::renderer_live_gpu::Vertex> vertices,
    float across,
    float down,
    float u,
    float v
) {
    constexpr float unit_place = 16;
    return std::ranges::any_of(vertices, [&](const auto& vertex) {
        return std::abs(vertex.x - unit_place) == across &&
               std::abs(vertex.z - unit_place) == down && vertex.u == u && vertex.v == v;
    });
}

/// A model whose faces have coordinates of their own is no type on the card,
/// and nothing is said of it. The frame's vertices draw it: each corner of a
/// face at its own coordinate times the picture's edge, held half a texel
/// inside the picture, on the pack's picture or on its owner's team's. The
/// picture is asked of the installed packs by its name, so a map's sun lights
/// it, and the texels the match kept stand in where no pack answers. The
/// model's shadow is read from the unit's picture, not cast by the card.
void check_a_pack_face() {
    const Claims claims;
    // Four columns and two rows, each texel its own colour; the second
    // row's second texel is nearly clear.
    const std::vector<uint8_t> kept = {
        200, 48, 40, 255, 48, 176, 64, 255, 56, 72, 208, 255, 232, 192, 48, 255,
        201, 49, 41, 255, 49, 177, 65, 40,  57, 73, 209, 255, 233, 193, 49, 255,
    };
    const uint8_t first[4] = {200, 48, 40, 255};

    PackStage pack;
    pack.body = {"packbody", kept.data(), 4, 2, false};
    gpu::bind_drawing_replacements(nullptr);
    {
        const Said said;
        OA_CHECK(pack.build());
        OA_CHECK(said.text.str().find("cannot draw") == std::string::npos);
    }
    const auto& types = pack.stage.scene.card_types;
    OA_CHECK(types.draw_types.size() == 1 && types.draw_types[0] == -1);
    OA_CHECK(types.types.size() == 1 && !types.types[0].drawable);
    OA_CHECK(types.refusal.empty());
    OA_CHECK(pack.stage.scene.cards.instances.empty());
    OA_CHECK(pack.stage.scene.cards.units.empty());
    const auto drawn = pack.unit_vertices();
    OA_CHECK(drawn.size() == 6);
    const float width = static_cast<float>(pack.stage.scene.texture_width);
    const float height = static_cast<float>(pack.stage.scene.texture_height);
    const auto at = find_texel(pack.stage.scene, first);
    OA_CHECK(at.has_value());
    if (at) {
        const auto x = static_cast<float>(at->x);
        const auto y = static_cast<float>(at->y);
        // Coordinate 0 of four texels is held at half a texel, coordinate 1
        // at three and a half, and a quarter lies on the first texel's far
        // edge; down two texels, 0 is half a texel and 1 one and a half.
        OA_CHECK(has_vertex(drawn, 0, 0, (x + 0.5F) / width, (y + 0.5F) / height));
        OA_CHECK(has_vertex(drawn, 4, 0, (x + 3.5F) / width, (y + 0.5F) / height));
        OA_CHECK(has_vertex(drawn, 4, 4, (x + 1.0F) / width, (y + 1.5F) / height));
        // A picture whose material leaves nothing out covers at every texel.
        const uint8_t* nearly_clear =
            pack.stage.scene.texture_rgba.data() +
            (static_cast<std::size_t>(at->y + 1) * pack.stage.scene.texture_width + at->x + 1) * 4;
        const uint8_t covered[4] = {49, 177, 65, 255};
        OA_CHECK(std::memcmp(nearly_clear, covered, 4) == 0);
    }
    // The owner's part: team 3's picture, entries 9 and 2 side by side, the
    // second triangle's corners at its top left, bottom right and bottom left.
    const uint8_t team_left[4] = {17, 19, 23, 255};
    const uint8_t team_right[4] = {30, 200, 90, 255};
    bool team_found = false;
    for (uint32_t y = 0; y < pack.stage.scene.texture_height && !team_found; ++y)
        for (uint32_t x = 0; x + 1 < pack.stage.scene.texture_width && !team_found; ++x) {
            const uint8_t* texel =
                pack.stage.scene.texture_rgba.data() +
                (static_cast<std::size_t>(y) * pack.stage.scene.texture_width + x) * 4;
            if (std::memcmp(texel, team_left, 4) != 0 || std::memcmp(texel + 4, team_right, 4) != 0)
                continue;
            team_found = true;
            const auto left = static_cast<float>(x);
            const auto top = static_cast<float>(y);
            OA_CHECK(has_vertex(drawn, 0, 0, (left + 0.5F) / width, (top + 0.5F) / height));
            OA_CHECK(has_vertex(drawn, 4, 4, (left + 1.5F) / width, (top + 0.5F) / height));
            OA_CHECK(has_vertex(drawn, 0, 4, (left + 0.5F) / width, (top + 0.5F) / height));
        }
    OA_CHECK(team_found);

    // Another owner's part shows that team's picture, which holds no entry 2.
    PackStage other;
    other.body = pack.body;
    OA_CHECK(other.build(5));
    OA_CHECK(!find_texel(other.stage.scene, team_right).has_value());

    // A cut-out material leaves the nearly clear texel out.
    PackStage cut;
    cut.body = {"packbody", kept.data(), 4, 2, true};
    OA_CHECK(cut.build());
    const auto cut_at = find_texel(cut.stage.scene, first);
    OA_CHECK(cut_at.has_value());
    if (cut_at) {
        const uint8_t* nearly_clear =
            cut.stage.scene.texture_rgba.data() +
            (static_cast<std::size_t>(cut_at->y + 1) * cut.stage.scene.texture_width + cut_at->x +
             1) *
                4;
        const uint8_t left_out[4] = {49, 177, 65, 0};
        OA_CHECK(std::memcmp(nearly_clear, left_out, 4) == 0);
    }

    // The installed packs answer to the picture's name: a side sun darkens
    // the pack's red as it darkens any installed face, and the kept texels
    // are not packed.
    {
        const SunGuard guard;
        PackStage lit;
        lit.body = {"packbody", kept.data(), 4, 2, false};
        OA_CHECK(install(lit.stage, "packbody", -1, solid(1, 1, 255, 0, 0), 1, 1));
        OA_CHECK(
            lit.stage.lookup.install_sun("dry", 255, 128, 128).status ==
            materials::InstallStatus::installed
        );
        gpu::bind_drawing_replacements(&lit.stage.lookup, "dry");
        OA_CHECK(lit.build());
        const uint8_t shaded[4] = {40, 0, 0, 255};
        const auto lit_at = find_texel(lit.stage.scene, shaded);
        OA_CHECK(lit_at.has_value());
        OA_CHECK(!find_texel(lit.stage.scene, first).has_value());
        if (lit_at) {
            const auto lit_width = static_cast<float>(lit.stage.scene.texture_width);
            const auto lit_height = static_cast<float>(lit.stage.scene.texture_height);
            // Every coordinate of a picture of one texel is held at its middle.
            OA_CHECK(has_vertex(
                lit.unit_vertices(),
                4,
                0,
                (static_cast<float>(lit_at->x) + 0.5F) / lit_width,
                (static_cast<float>(lit_at->y) + 0.5F) / lit_height
            ));
        }
        gpu::bind_drawing_replacements(nullptr);
    }

    // The unit's shadow: laid from its picture, since the card holds no type
    // to cast it from.
    PackStage shadowed;
    shadowed.body = pack.body;
    drawing::ModelState state{};
    state.image = oa::present::create_sprite(8, 8);
    state.image.sprite.key = 1;
    std::fill(state.image.pixels.begin(), state.image.pixels.end(), 1);
    oa::UnitDef definition{};
    shadowed.stage.inputs.graphics_flags =
        drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
    shadowed.state = &state;
    shadowed.type = &definition;
    OA_CHECK(shadowed.build());
    OA_CHECK(shadowed.stage.scene.card_types.draw_types.size() == 1);
    OA_CHECK(shadowed.stage.scene.shadow_count == 1);
    OA_CHECK(shadowed.stage.scene.cards.casts.empty());
}

/// A pack put in while a match runs can make its model where the freed one
/// lay, readied in the same place and drawn in the same pose. The card's type
/// of the freed model is not taken for it.
void check_a_model_at_a_freed_address() {
    const Claims claims;
    const std::vector<uint8_t> texels = {200, 48, 40, 255};
    PackStage pack;
    pack.body = {"packbody", texels.data(), 1, 1, false};
    pack.keeps_scene = true;
    pack.dressed = false;
    // Two owners in turn of the one model, which lives as long as the case.
    const std::shared_ptr<models::Model> lasting = pack.stage.source;
    const auto owned_again = [&] {
        return std::shared_ptr<models::Model>(lasting.get(), [](models::Model*) {});
    };
    gpu::bind_drawing_replacements(nullptr);
    pack.stage.source = owned_again();
    // The first frame makes the type, and the second notes it for the pose.
    OA_CHECK(pack.build());
    OA_CHECK(pack.build());
    const auto& found = pack.stage.scene.card_types.draw_types;
    OA_CHECK(found.size() == 1 && found[0] >= 0);
    pack.dressed = true;
    pack.stage.source = owned_again();
    OA_CHECK(pack.build());
    OA_CHECK(found.size() == 1 && found[0] == -1);
    OA_CHECK(pack.unit_vertices().size() == 6);
}

/// The longest picture a pack's model may show does not fit the atlas a match
/// starts with beside the ground, so the atlas grows for it. More such pictures
/// than the largest atlas holds are packed at half their edges, and every face
/// is drawn.
void check_the_longest_pack_pictures() {
    const Claims claims;
    constexpr uint32_t edge = 2044;
    static_assert(edge == scenes::longest_colour_picture_edge);
    constexpr std::size_t face_vertices = 3;
    gpu::bind_drawing_replacements(nullptr);
    const std::vector<uint8_t> first = solid(edge, edge, 200, 48, 40);
    PackStage pack;
    pack.body = {"packbody", first.data(), edge, edge, false};
    pack.keeps_scene = true;
    OA_CHECK(pack.build());
    const uint8_t shown[4] = {200, 48, 40, 255};
    OA_CHECK(find_texel(pack.stage.scene, shown).has_value());
    OA_CHECK(pack.unit_vertices().size() == 2 * face_vertices);

    std::vector<std::vector<uint8_t>> texels;
    std::vector<scenes::ColourPicture> pictures;
    for (const uint8_t red : {uint8_t{10}, uint8_t{20}, uint8_t{30}, uint8_t{40}}) {
        texels.push_back(solid(edge, edge, red, 48, 40));
        pictures.push_back({"packmore", texels.back().data(), edge, edge, false});
    }
    PackStage crowded;
    crowded.body = pack.body;
    crowded.keeps_scene = true;
    crowded.add_faces(pictures);
    OA_CHECK(crowded.build());
    OA_CHECK(crowded.stage.scene.coarseness == 1);
    OA_CHECK(crowded.unit_vertices().size() == 6 * face_vertices);
    // The next frame keeps the smaller pictures, and packs nothing again.
    const uint64_t packed = crowded.stage.scene.texture_revision;
    OA_CHECK(crowded.build());
    OA_CHECK(crowded.unit_vertices().size() == 6 * face_vertices);
    OA_CHECK(crowded.stage.scene.texture_revision == packed);
}

} // namespace

int main() {
    check_one_face();
    check_which_frame();
    check_one_column_twice();
    check_the_first_frame();
    check_the_palette_frame();
    check_a_compressed_frame();
    check_two_pictures();
    check_an_emptied_atlas();
    check_a_spare_block();
    check_the_atlas_height();
    check_the_rows();
    check_a_lit_face();
    check_a_pack_face();
    check_a_model_at_a_freed_address();
    check_the_longest_pack_pictures();
    return oa::test::check_exit_status();
}
