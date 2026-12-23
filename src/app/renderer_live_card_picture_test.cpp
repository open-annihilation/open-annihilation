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
#include "oa/sim/model_runtime/instance.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace live = oa::app::renderer_live_scene;
namespace models = oa::formats::objects3d;
namespace drawing = oa::present::model;
namespace materials = oa::present::materials;
namespace gpu = oa::present::gpu_world;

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

/// A graphics pack's model with pictures of its own is drawn turned in the
/// game's own faces, as one without them is: a face the pack covers in
/// colours of its own, and one it gives its owner's colour, each keep the
/// installed picture of the texture the game names there. So both where the
/// card draws the model and where the frame's vertices do.
void check_a_dressed_model() {
    const Claims claims;
    const std::vector<uint8_t> own_texels = {200, 48, 40, 255};
    const oa::present::scene::ColourPicture own{"own", own_texels.data(), 1, 1, false};
    const std::array<oa::present::scene::PicturePoint, 3> corners{{{0, 0}, {65536, 0}, {0, 65536}}};
    const uint8_t team_index = kFallback;
    std::array<oa::present::scene::FacePicture, 10> team{};
    team.fill({&team_index, 1, 1});
    const auto picture = solid(1, 1, 90, 160, 230);
    const uint8_t shown[4] = {90, 160, 230, 255};
    for (const bool on_card : {true, false})
        for (const bool owner_colour : {true, false}) {
            Stage stage;
            stage.inputs.models_on_card = on_card;
            OA_CHECK(install(stage, "panel", 0, picture, 1, 1));
            gpu::bind_drawing_replacements(&stage.lookup, "");
            add_face(stage, "panel", 0, true, 0);
            prepare(stage);
            live::BoundTestInputs bound(stage.inputs);
            drawing::PreparedObject& object = stage.prepared.objects[0];
            object.game_faces = object.faces;
            for (auto& face : object.faces) {
                face.corners = corners;
                face.picture = nullptr;
                face.cursor = nullptr;
                face.sequence = {};
                face.flags = 0;
                if (owner_colour) {
                    face.sequence = team;
                    face.flags = oa::present::scene::face_animated | oa::present::scene::face_team;
                } else {
                    face.colours = &own;
                }
            }
            stage.prepared.mesh_objects[0] = drawing::mesh_object(object);
            stage.prepared.mesh.from_pack = true;
            OA_CHECK(live::build(bound.get(), stage.scene, stage.error));
            OA_CHECK(find_texel(stage.scene, shown).has_value());
            OA_CHECK(stage.scene.model_count == 1);
            OA_CHECK(on_card == !stage.scene.cards.instances.empty());
        }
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
    check_a_dressed_model();
    return oa::test::check_exit_status();
}
