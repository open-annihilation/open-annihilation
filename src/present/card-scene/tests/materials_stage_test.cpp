// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A graphics pack's pictures on the card (materials_stage.hpp), on SDL's
// software renderer, with a lookup, a frame and rules made here: a face's
// picture for each wearer, a sprite's stretched over the sprite's own box, and
// a map's cut into pages. Without a pack each has none.

#include "oa/present/card_scene/materials_stage.hpp"

#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/renderer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scene_card.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

namespace card = oa::present::card;
namespace gw = oa::present::gpu_world;
namespace materials = oa::present::materials;
namespace renderer = oa::present::renderer;
namespace scene = oa::present::scene;
using oa::app::card_scene::FaceWearer;
using oa::app::card_scene::MaterialsStage;
using oa::present::ColourTables;
using oa::present::PictureUse;
using Colour = oa::test::CardColour;

constexpr int32_t canvas = 64;
constexpr int32_t side = 8;
constexpr uint8_t ink = 7;
constexpr Colour ground{20, 30, 40};
constexpr Colour own{200, 0, 0};

/// The four texels of a picture two across, row by row.
constexpr std::array<Colour, 4> quarters{{{0, 250, 0}, {0, 0, 250}, {250, 250, 0}, {0, 250, 250}}};

/// Rules of one palette for each of two sets, and two teams' shades.
struct Rules {
    std::array<std::array<uint8_t, 1024>, 2> palettes{};
    std::array<std::array<uint8_t, 3>, 2> ramps{{{1, 2, 3}, {4, 5, 6}}};
    oa::present::GameRenderProfile profile{};

    Rules() {
        for (std::size_t set = 0; set < palettes.size(); ++set)
            for (std::size_t index = 0; index < 256; ++index)
                palettes[set][index * 4] = static_cast<uint8_t>(index * 10 + set);
        palettes[0][ink * 4] = own[0];
        profile.context = this;
        profile.colours = [](void* context, PictureUse, uint8_t set) {
            ColourTables colours;
            colours.palette = static_cast<Rules*>(context)->palettes[set];
            return colours;
        };
        profile.team_ramp = [](void* context, uint8_t, uint8_t team) {
            return std::span<const uint8_t>(static_cast<Rules*>(context)->ramps[team]);
        };
    }

    Rules(const Rules&) = delete;
    Rules& operator=(const Rules&) = delete;
};

/// Has Full 3D's claims stand while a check runs, and binds no pack after it.
struct FullPicture {
    FullPicture() {
        renderer::Hooks hooks;
        hooks.capabilities = [](void*) {
            renderer::Capabilities can;
            can.programmable_materials = true;
            can.uses_card = true;
            can.draws_on_card = true;
            return can;
        };
        renderer::engine_session().add(renderer::Path::live, hooks);
    }

    ~FullPicture() {
        gw::bind_drawing_replacements(nullptr);
        renderer::engine_session().remove(renderer::Path::live);
    }

    FullPicture(const FullPicture&) = delete;
    FullPicture& operator=(const FullPicture&) = delete;
};

/// Installs a picture two texels across for a name.
void install_quarters(materials::Lookup& lookup, std::string_view name) {
    std::vector<uint8_t> texels;
    for (const Colour& colour : quarters)
        texels.insert(texels.end(), {colour[0], colour[1], colour[2], 255});
    materials::TextureAsset asset;
    asset.name = name;
    asset.picture.width = 2;
    asset.picture.height = 2;
    asset.picture.pixels = texels;
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);
}

/// A face takes the pack's picture, one for every unit where it holds its own
/// colours and one for each set where it holds indices; it is forgotten with
/// the pack.
void test_faces() {
    const FullPicture full;
    const Rules rules;
    materials::Lookup lookup;
    install_quarters(lookup, "skin");
    const std::array<uint8_t, 1> index{5};
    materials::TextureAsset indexed;
    indexed.name = "cloth";
    indexed.picture = {1, 1, index, materials::PixelFormat::palette8};
    OA_CHECK(lookup.install(indexed).status == materials::InstallStatus::installed);

    MaterialsStage stage;
    OA_CHECK(stage.follow(rules.profile));
    OA_CHECK(stage.face("skin", 0, {}) == nullptr);
    gw::bind_drawing_replacements(&lookup);
    OA_CHECK(stage.follow(rules.profile));
    OA_CHECK(!stage.follow(rules.profile));
    const auto* skin = stage.face("SKIN", 3, FaceWearer{0, 1});
    OA_CHECK(skin != nullptr && skin->width == 2 && skin->height == 2 && !skin->cut_out);
    if (skin != nullptr)
        for (std::size_t texel = 0; texel < quarters.size(); ++texel)
            for (std::size_t channel = 0; channel < 3; ++channel)
                OA_CHECK(skin->texels[texel * 4 + channel] == quarters[texel][channel]);
    OA_CHECK(stage.face("SKIN", 3, FaceWearer{1, 0}) == skin);
    OA_CHECK(stage.face("other", 0, {}) == nullptr);
    const auto* first = stage.face("cloth", 0, FaceWearer{0, 0});
    const auto* second = stage.face("cloth", 0, FaceWearer{1, 0});
    OA_CHECK(first != nullptr && second != nullptr && first != second);
    if (first != nullptr && second != nullptr)
        OA_CHECK(first->texels[0] == 50 && second->texels[0] == 51);
    OA_CHECK(stage.face("cloth", 0, FaceWearer{1, 0}) == second);

    gw::bind_drawing_replacements(nullptr);
    OA_CHECK(stage.follow(rules.profile));
    OA_CHECK(stage.face("skin", 3, {}) == nullptr);
}

/// A sprite that a pack names shows the pack's picture over its own box, and
/// one that none names, or that has no name, its own.
void test_sprites() {
    const FullPicture full;
    const Rules rules;
    materials::Lookup lookup;
    install_quarters(lookup, "flame");
    gw::bind_drawing_replacements(&lookup);
    oa::test::SceneCard shown(canvas, canvas);
    scene::Frame frame;
    shown.fit(frame);
    oa::formats::gaf::RenderedFrame square;
    square.width = side;
    square.height = side;
    square.pixels.assign(std::size_t{side} * side, ink);
    square.coverage.assign(std::size_t{side} * side, 1);
    const std::array<scene::PictureName, 2> names{{{"Flame", 9}, {"smoke", 0}}};
    const auto add = [&](int32_t x, const scene::PictureName* name, uint64_t key) {
        frame.draws.push_back(
            {scene::DrawKind::sprite, static_cast<uint32_t>(frame.sprites.size())}
        );
        scene::SpriteDraw sprite;
        sprite.frame = &square;
        sprite.place = {x, 16};
        sprite.key = key;
        sprite.use = PictureUse::effect;
        sprite.name = name;
        frame.sprites.push_back(sprite);
    };
    add(8, &names[0], 1);
    add(24, &names[1], 2);
    add(40, nullptr, 3);
    // Two shadows a row below, one with a name the pack holds.
    for (const auto* name : {&names[0], static_cast<const scene::PictureName*>(nullptr)}) {
        add(name != nullptr ? 8 : 24, name, name != nullptr ? 4 : 5);
        frame.sprites.back().place.y = 40;
        frame.sprites.back().shadow = true;
    }
    MaterialsStage stage;
    OA_CHECK(stage.follow(rules.profile));
    auto inputs = shown.inputs(frame, rules.profile);
    inputs.materials = &stage;
    shown.draw(inputs, ground);
    OA_CHECK(shown.at(9, 17) == quarters[0] && shown.at(14, 17) == quarters[1]);
    OA_CHECK(shown.at(9, 22) == quarters[2] && shown.at(14, 22) == quarters[3]);
    OA_CHECK(shown.at(7, 17) == ground && shown.at(16, 17) == ground);
    OA_CHECK(shown.at(26, 18) == own && shown.at(42, 18) == own);
    // Both shadows are the game's own.
    OA_CHECK(shown.at(9, 41) != ground && shown.at(9, 41) == shown.at(25, 41));
    OA_CHECK(shown.at(14, 46) == shown.at(30, 46));

    gw::bind_drawing_replacements(nullptr);
    OA_CHECK(stage.follow(rules.profile));
    shown.stage.destroy_pages();
    shown.stage.end_match();
    shown.draw(inputs, ground);
    OA_CHECK(shown.at(9, 17) == own && shown.at(14, 22) == own);
}

/// The ground takes the pack's picture of its map, at its own scale and place,
/// and one of another size is left out.
void test_ground() {
    const FullPicture full;
    const Rules rules;
    constexpr uint32_t across = 2 * gw::tile_edge * 2;
    constexpr uint32_t down = 1 * gw::tile_edge * 2;
    std::vector<uint8_t> texels;
    for (uint32_t y = 0; y < down; ++y)
        for (uint32_t x = 0; x < across; ++x)
            texels.insert(texels.end(), {uint8_t(x), uint8_t(y), 9, 255});
    materials::Lookup lookup;
    materials::TextureAsset asset;
    asset.name = "maps/some map.tnt";
    asset.picture.width = across;
    asset.picture.height = down;
    asset.picture.pixels = texels;
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);
    gw::bind_drawing_replacements(&lookup);
    oa::test::SceneCard shown(canvas, canvas);
    scene::TerrainSource terrain{};
    terrain.cells_x = 2;
    terrain.cells_y = 1;
    terrain.revision = 1;
    terrain.name = "maps/Some Map.tnt";
    MaterialsStage stage;
    OA_CHECK(stage.follow(rules.profile));
    OA_CHECK(stage.ensure_ground(shown.executor, terrain, 0, nullptr, nullptr));
    OA_CHECK(stage.ensure_ground(shown.executor, terrain, 0, nullptr, nullptr));
    oa::app::full_terrain::TerrainView view;
    view.camera_x = 4;
    view.scale = 2.0F;
    view.width = canvas;
    view.height = canvas;
    card::CardFrame built;
    OA_CHECK(stage.append_ground(built, view, {}, nullptr) > 0);
    OA_CHECK(shown.executor.execute(built, nullptr) && SDL_FlushRenderer(shown.renderer));
    OA_CHECK((shown.at(0, 0) == Colour{8, 0, 9}));
    OA_CHECK((shown.at(21, 33) == Colour{29, 33, 9}));

    // Another map's name, a map of another size, and a machine without room.
    terrain.revision = 2;
    terrain.name = "maps/other.tnt";
    OA_CHECK(!stage.ensure_ground(shown.executor, terrain, 0, nullptr, nullptr));
    terrain.revision = 3;
    terrain.name = "maps/Some Map.tnt";
    terrain.cells_y = 2;
    OA_CHECK(!stage.ensure_ground(shown.executor, terrain, 0, nullptr, nullptr));
    terrain.revision = 4;
    terrain.cells_y = 1;
    const auto full_machine = [](void*, std::size_t) { return false; };
    OA_CHECK(!stage.ensure_ground(shown.executor, terrain, 0, full_machine, nullptr));
    terrain.revision = 5;
    OA_CHECK(stage.ensure_ground(shown.executor, terrain, 0, nullptr, nullptr));
    stage.close(shown.executor);
}

} // namespace

int main() {
    test_faces();
    test_sprites();
    test_ground();
    return oa::test::check_exit_status();
}
