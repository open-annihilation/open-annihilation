// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "planner.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace oa::fixture_game {
namespace {

namespace scene = oa::present::scene;

constexpr int32_t fixed_one = 65536;
/// Half the side of the selection box, in map pixels.
constexpr int32_t box_reach = 24;
/// The particle's height over the ground, and half its side.
constexpr int32_t spark_height = 64;
constexpr int32_t spark_reach = 2;

/// A place on the ground, or over it.
scene::FixedPoint placed(int32_t x, int32_t z, int32_t above = 0) {
    return {x * fixed_one, (height_at(x, z) + above) * fixed_one, z * fixed_one};
}

/// Where a place shows, in map pixels from the frame's first.
scene::FramePoint seen(const scene::FixedPoint& at, const Shown& shown) {
    return {at.x / fixed_one - shown.left, (at.z - at.y / 2) / fixed_one - shown.top};
}

/// An ink's red, green and blue.
scene::Rgb colour(const Profile& profile, Ink ink) {
    const auto& rules = profile.rules();
    const auto tables = rules.colours(rules.context, oa::present::PictureUse::effect, 0);
    const auto from = std::size_t{ink} * 4;
    return {tables.palette[from], tables.palette[from + 1], tables.palette[from + 2]};
}

} // namespace

void fixture_plan_frame(const Profile& profile, const Shown& shown, scene::Frame& frame) {
    frame = {};
    frame.view.camera_x = shown.left;
    frame.view.camera_y = shown.top;
    frame.view.scale = shown.zoom;
    frame.view.width = shown.width;
    frame.view.height = shown.height;
    frame.view.clip = {0, 0, shown.width, shown.height};
    frame.shown_map_width = map_cells_x * cell_pixels;
    frame.shown_map_height = map_cells_y * cell_pixels;
    const auto draw = [&](scene::DrawKind kind, std::size_t index) {
        frame.draws.push_back({kind, static_cast<uint32_t>(index)});
    };
    for (const auto& tower : towers) {
        scene::MeshDraw mesh;
        mesh.id = static_cast<uint32_t>(frame.meshes.size() + 1);
        mesh.type = 1;
        mesh.owner = tower.team;
        mesh.team = tower.team;
        mesh.model = &profile.tower();
        mesh.pose = &tower;
        mesh.pose_revision = 1;
        mesh.first_piece = static_cast<uint32_t>(frame.mesh_pieces.size());
        mesh.piece_count = 1;
        mesh.position = placed(tower.x, tower.z);
        mesh.footprint_x = 2;
        mesh.footprint_z = 2;
        mesh.structure = true;
        mesh.drawn = true;
        frame.mesh_pieces.push_back(profile.piece());
        draw(scene::DrawKind::model, frame.meshes.size());
        frame.meshes.push_back(std::move(mesh));
    }
    const auto& chosen = towers.front();
    constexpr std::array<std::array<int32_t, 2>, 5> corners{
        {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}}
    };
    for (std::size_t side = 0; side + 1 < corners.size(); ++side) {
        const auto corner = [&](std::size_t at) {
            return placed(
                chosen.x + corners[at][0] * box_reach, chosen.z + corners[at][1] * box_reach
            );
        };
        const auto from = corner(side);
        const auto to = corner(side + 1);
        const auto first = seen(from, shown);
        const auto last = seen(to, shown);
        scene::LineDraw line{first.x, first.y, last.x, last.y, colour(profile, ink_selection)};
        line.world = std::array{from, to};
        draw(scene::DrawKind::selection_line, frame.lines.size());
        frame.lines.push_back(line);
    }
    const auto spark = placed(chosen.x, chosen.z, spark_height);
    const auto at = seen(spark, shown);
    const auto scaled = [&](int32_t pixel) {
        return static_cast<int32_t>(std::lround(static_cast<float>(pixel) * shown.zoom));
    };
    scene::SquareDraw square;
    square.left = std::clamp(scaled(at.x) - spark_reach, 0, shown.width);
    square.right = std::clamp(scaled(at.x) + spark_reach, 0, shown.width);
    square.top = std::clamp(scaled(at.y) - spark_reach, 0, shown.height);
    square.bottom = std::clamp(scaled(at.y) + spark_reach, 0, shown.height);
    square.color = colour(profile, ink_spark);
    draw(scene::DrawKind::pixel_square, 0);
    frame.squares.push_back(square);
    frame.spatial_particles.push_back({spark, square.color, true});
}

} // namespace oa::fixture_game
