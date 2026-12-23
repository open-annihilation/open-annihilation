// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live scene's inputs as its tests write them: a tile map and a list of
// TA's planned draws, which they may change in place between frames. Each call
// binds the map and describes the draws as the game does.
#pragma once

#include "live_scene_frame.hpp"
#include "map_terrain.hpp"
#include "renderer_live_scene.hpp"
#include "world_draws.hpp"

#include "oa/core/world.h"
#include "oa/present/model/model_draw.hpp"
#include "oa/present/model/model_library.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

namespace oa::app::renderer_live_scene {

/// Inputs over a tile map and a planned list.
struct TestInputs : Inputs {
    const formats::tnt::Map* map{};
    WorldDrawList* draws{};
    uint16_t graphics_flags{};
    int32_t sea_level{};
    std::array<uint8_t, full::team_colour_players> team_colors{};
    int32_t camera_x{};
    int32_t camera_y{};
};

/// Fills in what the library gives an object it prepares and a test's own
/// leaves out: the faces and their pictures.
///
/// @param object the test's object, as it stands
inline void finish_test_object(present::model::PreparedObject& object) {
    namespace model = present::model;
    // A picture keeps its address for a sprite as long as the tests run, as
    // the library's does while the model lives.
    static std::map<const Sprite*, std::unique_ptr<present::scene::FacePicture>> fixed;
    static std::map<const model::TextureSequence*, std::vector<present::scene::FacePicture>> runs;
    const auto picture_of = [](const Sprite& sprite) {
        return present::scene::FacePicture{
            sprite.encoding == OA_SPRITE_RAW ? static_cast<const uint8_t*>(sprite.data) : nullptr,
            sprite.width,
            sprite.height
        };
    };
    object.faces.clear();
    for (auto& primitive : object.primitives) {
        present::scene::MeshFace face;
        face.primitive = primitive.source_index;
        face.flags = primitive.flags;
        face.color = primitive.color;
        if (primitive.frame != nullptr) {
            auto& picture = fixed[primitive.frame];
            if (!picture)
                picture = std::make_unique<present::scene::FacePicture>();
            *picture = picture_of(*primitive.frame);
            face.picture = picture.get();
        }
        if (primitive.texture != nullptr) {
            auto& pictures = runs[primitive.texture];
            pictures.resize(primitive.texture->frames.size());
            std::ranges::transform(primitive.texture->frames, pictures.begin(), picture_of);
            face.sequence = pictures;
            face.cursor = &primitive.cursor;
        }
        object.faces.push_back(face);
    }
}

/// Finishes every object of a test's model, and names them in its mesh.
///
/// @param prepared the test's model, as it stands
/// @param handle the model it covers
inline void finish_test_model(
    present::model::PreparedModel& prepared,
    const std::shared_ptr<const formats::objects3d::Model>& handle
) {
    prepared.mesh_objects.clear();
    for (auto& object : prepared.objects) {
        finish_test_object(object);
        prepared.mesh_objects.push_back(present::model::mesh_object(object));
    }
    prepared.mesh = {handle.get(), handle, prepared.mesh_objects};
}

/// Binds a test's inputs for one call.
class BoundTestInputs {
  public:

    /// @param inputs the test's inputs; without a map they have no terrain,
    ///     and without a list no frame
    explicit BoundTestInputs(const TestInputs& inputs) : inputs_(inputs) {
        // A match binds its map once; a test's keeps one source too, bound
        // again for whatever the test changed.
        static std::map<const formats::tnt::Map*, std::unique_ptr<MapTerrain>> sources;
        if (inputs.map != nullptr) {
            auto& terrain = sources[inputs.map];
            if (terrain)
                terrain->bind(*inputs.map);
            else
                terrain = std::make_unique<MapTerrain>(*inputs.map);
            inputs_.terrain = &terrain->source();
        }
        if (inputs.draws == nullptr)
            return;
        static const auto world = std::make_unique<World>();
        world->game.sea_level = static_cast<decltype(world->game.sea_level)>(inputs.sea_level);
        present::model::ModelRenderer renderer;
        renderer.world = world.get();
        renderer.graphics_flags = inputs.graphics_flags;
        renderer.camera_x = inputs.camera_x;
        renderer.camera_y = inputs.camera_y;
        renderer.moving_pieces_once_built = inputs.moving_pieces_once_built;
        renderer.policy = inputs.policy;
        std::copy_n(
            inputs.team_colors.begin(),
            std::min(inputs.team_colors.size(), std::size(renderer.team_colors)),
            renderer.team_colors
        );
        auto& list = *inputs.draws;
        std::unordered_set<const present::model::PreparedModel*> finished;
        for (const auto& draw : list.models)
            if (draw.model.prepared != nullptr && draw.model.instance != nullptr &&
                finished.insert(draw.model.prepared).second)
                finish_test_model(
                    const_cast<present::model::PreparedModel&>(*draw.model.prepared),
                    draw.model.instance->model_handle()
                );
        const auto finish_part = [](present::scene::ObjectPart& part,
                                    const present::model::PreparedObject* object) {
            if (object == nullptr)
                return;
            finish_test_object(const_cast<present::model::PreparedObject&>(*object));
            part.faces = present::model::mesh_object(*object);
        };
        for (std::size_t at = 0; at < list.projectile_rasters.size(); ++at) {
            finish_part(list.projectiles[at].body, list.projectile_rasters[at].body);
            finish_part(list.projectiles[at].child, list.projectile_rasters[at].child);
        }
        name_planned_frame(inputs_, list, renderer);
        // The game draws no model without a state; a test may leave out one
        // that would say nothing.
        static present::model::ModelState blank;
        std::vector<ModelDraw*> lent;
        // A test of a unit's cached picture alone leaves out its model.
        static const auto nothing = std::make_shared<formats::objects3d::Model>();
        static auto still = sim::model_runtime::make_instance(nothing);
        static present::model::PreparedModel bare;
        std::vector<ModelDraw*> pictured;
        for (auto& draw : list.models)
            if (draw.model.state == nullptr) {
                draw.model.state = &blank;
                lent.push_back(&draw);
            } else if (draw.model.instance == nullptr && draw.model.prepared == nullptr) {
                finish_test_model(bare, nothing);
                draw.model.instance = &still;
                draw.model.prepared = &bare;
                pictured.push_back(&draw);
            }
        describe_meshes(list, renderer);
        // A test's sea may lie higher than a match's byte holds.
        list.view.sea_level = inputs.sea_level;
        for (auto* draw : lent)
            draw->model.state = nullptr;
        for (auto* draw : pictured) {
            draw->model.instance = nullptr;
            draw->model.prepared = nullptr;
        }
        // A structure without a model still levels its ground.
        for (std::size_t at = 0; at < list.models.size(); ++at) {
            const auto& draw = list.models[at];
            const auto* unit = draw.model.unit;
            if (unit == nullptr && draw.stand_in >= 0 &&
                static_cast<std::size_t>(draw.stand_in) < list.stand_ins.size())
                unit = &list.stand_ins[static_cast<std::size_t>(draw.stand_in)];
            auto& mesh = list.meshes[at];
            if (unit == nullptr || mesh.model != nullptr)
                continue;
            mesh.drawn = draw.plan.linked.drawn;
            mesh.structure = (unit->flags & OA_UNIT_FLAG_BUILDING) != 0;
            mesh.position = scene_position(draw.shown_position.value_or(unit->position));
            mesh.footprint_x = unit->footprint_x;
            mesh.footprint_z = unit->footprint_z;
        }
    }

    /// @return the inputs as the product takes them
    [[nodiscard]] Inputs& get() noexcept { return inputs_; }

  private:

    Inputs inputs_{};
};

/// Builds a scene from a test's inputs (build).
[[nodiscard]] inline bool build(const TestInputs& inputs, Scene& scene, std::string& error) {
    BoundTestInputs bound(inputs);
    return build(bound.get(), scene, error);
}

/// Starts a frame's bounds from a test's inputs (begin_root_prefix_bounds).
inline void begin_root_prefix_bounds(
    TestInputs& inputs, Scene& scene, std::size_t byte_limit = RootPrefixBoundsMemo::storage_limit
) {
    if (inputs.draws != nullptr)
        inputs.planned = inputs.draws->models;
    begin_root_prefix_bounds(static_cast<Inputs&>(inputs), scene, byte_limit);
}

/// Checks a recipe against a test's inputs (root_prefix_supported).
[[nodiscard]] inline bool root_prefix_supported(
    const TestInputs& inputs, const ModelDraw& draw, const RootPrefixRecipe& recipe
) {
    BoundTestInputs bound(inputs);
    return root_prefix_supported(static_cast<const Inputs&>(bound.get()), draw, recipe);
}

/// Returns an instance's pieces as a frame holds them.
///
/// @param pieces the posed pieces
/// @param shown the points some of them are drawn at instead of their own
[[nodiscard]] inline std::vector<present::scene::MeshPiece> test_pieces(
    std::span<const sim::model_runtime::PieceState> pieces,
    std::span<const std::vector<formats::objects3d::FixedVector3>> shown = {}
) {
    std::vector<present::scene::MeshPiece> listed;
    for (std::size_t at = 0; at < pieces.size(); ++at) {
        listed.push_back(
            {pieces[at].object_index,
             static_cast<uint8_t>(pieces[at].flags),
             pieces[at].transformed_vertices}
        );
        if (at < shown.size())
            listed.back().points = shown[at];
    }
    return listed;
}

/// Returns the type of an instance of a test's model (card_type).
[[nodiscard]] inline int32_t card_type(
    CardTypes& types,
    const sim::model_runtime::Instance& instance,
    present::model::PreparedModel& prepared,
    std::optional<body_lod::Quality> detail = {}
) {
    finish_test_model(prepared, instance.model_handle());
    return card_type(types, prepared.mesh, test_pieces(instance.pieces()), false, detail);
}

/// Lists a test's posed pieces (card_positions).
[[nodiscard]] inline int64_t card_positions(
    ModelCards& cards,
    uint32_t type_index,
    const CardType& type,
    std::span<const sim::model_runtime::PieceState> pieces,
    std::span<const std::vector<formats::objects3d::FixedVector3>> shown
) {
    return card_positions(cards, type_index, type, test_pieces(pieces, shown));
}

} // namespace oa::app::renderer_live_scene
