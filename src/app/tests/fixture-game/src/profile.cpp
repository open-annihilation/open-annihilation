// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "profile.hpp"

#include "oa/present/model_pipeline.hpp"

#include <stdexcept>
#include <string_view>

namespace oa::fixture_game {
namespace {

namespace scene = oa::present::scene;
using oa::present::PictureUse;

/// The rule of the teams' pictures: a sequence named emblem, a picture a team.
bool fixture_team_sequence(
    void* context, std::string_view /*archive*/, std::string_view sequence, std::size_t frames
) {
    ++static_cast<RuleReads*>(context)->teams;
    return frames == team_count &&
           oa::present::model_pipeline::fold_texture_name(sequence) == "emblem";
}

} // namespace

Profile::Profile(Assets& assets) : assets_(assets) {
    terrain_.context = &assets_;
    terrain_.revision = scene::new_terrain_revision();
    terrain_.cells_x = map_cells_x;
    terrain_.cells_y = map_cells_y;
    terrain_.pictures = ground_pictures;
    terrain_.picture_side = cell_pixels;
    terrain_.cell = [](void*, int32_t x, int32_t y) { return scene::TerrainCell{ground_at(x, y)}; };
    terrain_.indices = [](void* context, uint32_t picture) {
        return static_cast<const Assets*>(context)->ground[picture].data();
    };
    terrain_.height = [](void*, int32_t x, int32_t z) { return height_at(x, z); };

    minimap_.context = this;
    minimap_.picture = [](void* context, int32_t, int32_t) {
        auto& self = *static_cast<Profile*>(context);
        ++self.reads_.radar;
        constexpr int32_t across = map_cells_x * radar_cell;
        return scene::MinimapPicture{self.assets_.radar, across, map_cells_y * radar_cell, across};
    };

    cursors_.context = this;
    cursors_.frame = [](void* context, int32_t, int32_t) {
        auto& self = *static_cast<Profile*>(context);
        ++self.reads_.cursors;
        oa::present::CursorPicture picture;
        picture.width = cursor_side;
        picture.height = cursor_side;
        picture.indices = self.assets_.cursor;
        picture.key = ink_clear;
        return picture;
    };

    rules_.context = this;
    rules_.colours = [](void* context, PictureUse, uint8_t) {
        auto& self = *static_cast<Profile*>(context);
        ++self.reads_.colours;
        oa::present::ColourTables tables;
        tables.palette = self.assets_.palette;
        tables.shade = self.assets_.shade;
        return tables;
    };
    rules_.team_sequence =
        [](void* context, std::string_view archive, std::string_view sequence, std::size_t frames) {
            return fixture_team_sequence(
                &static_cast<Profile*>(context)->reads_, archive, sequence, frames
            );
        };
    rules_.model.texture_key = ink_clear;
    rules_.model.image_key = ink_clear;
    rules_.minimap = &minimap_;
    rules_.terrain = &terrain_;
    rules_.cursors = &cursors_;
    bind_tower();
}

void Profile::bind_tower() {
    namespace pipeline = oa::present::model_pipeline;
    for (std::size_t team = 0; team < team_count; ++team)
        emblems_[team] = {assets_.emblems[team].data(), emblem_side, emblem_side};
    const auto& object = assets_.tower->objects.front();
    faces_.reserve(object.primitives.size());
    for (std::size_t at = 0; at < object.primitives.size(); ++at) {
        const auto& primitive = object.primitives[at];
        scene::MeshFace face;
        face.primitive = static_cast<uint32_t>(at);
        if (primitive.is_colored != 0) {
            face.flags = scene::face_colored;
            face.color = static_cast<uint8_t>(primitive.color_index);
        } else {
            const bool team =
                pipeline::is_team_sequence(rules_, {}, primitive.texture_name, team_count);
            if (pipeline::classify_texture_binding(team_count, team) !=
                pipeline::TextureBinding::team)
                throw std::runtime_error("The fixture's tower has a picture of no team.");
            face.flags = scene::face_animated | scene::face_team;
            face.sequence = emblems_;
        }
        faces_.push_back(face);
    }
    object_.faces = faces_;
    tower_.model = assets_.tower.get();
    tower_.owner = assets_.tower;
    tower_.objects = {&object_, 1};
    piece_.flags = scene::piece_visible;
    piece_.points = object.vertices;
}

} // namespace oa::fixture_game
