// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/frame.hpp"

#include "oa/kingdoms/core/unit.h"

#include <utility>

namespace oa::kingdoms::present::scene {
namespace {

using oa::present::scene::DrawKind;
using oa::present::scene::MeshDraw;
using oa::present::scene::ProjectileDraw;

/// Counts a world coordinate from the camera, with 32-bit wrap.
int32_t from_camera(int32_t world, int32_t camera) noexcept {
    return static_cast<int32_t>(
        static_cast<uint32_t>(world) - (static_cast<uint32_t>(camera) << 16)
    );
}

} // namespace

uint32_t record_mesh(KingdomsFrame& frame, const MeshRequest& request, std::size_t first_piece) {
    const auto place = static_cast<uint32_t>(frame.meshes.size());
    MeshDraw mesh{};
    mesh.id = request.id;
    mesh.type = request.type;
    mesh.owner = request.owner;
    mesh.team = request.team;
    mesh.colour_set = request.colour_set;
    mesh.model = request.model;
    mesh.pose = request.pose;
    // The match poses a model again without saying whether it moved.
    mesh.pose_revision = frame.revision;
    mesh.first_piece = static_cast<uint32_t>(first_piece);
    mesh.piece_count = static_cast<uint32_t>(frame.mesh_pieces.size() - first_piece);
    mesh.position = {request.position.x, request.position.y, request.position.z};
    mesh.turn = request.turn;
    mesh.drawn = true;
    mesh.lit = request.lit;
    mesh.structure = request.structure;
    mesh.own = request.own;
    mesh.digger = (request.traits & OA_KINGDOMS_TRAIT_DIGGER) != 0;
    mesh.floats = (request.traits & OA_KINGDOMS_TRAIT_FLOATER) != 0;
    mesh.hovers = (request.traits & OA_KINGDOMS_TRAIT_CAN_HOVER) != 0;
    mesh.flies = (request.traits & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    mesh.translucent = request.translucent;
    mesh.scenery = request.scenery;
    mesh.cover = request.cover;
    mesh.piece_still = true;
    frame.draws.push_back({DrawKind::model, place});
    frame.meshes.push_back(std::move(mesh));
    return place;
}

void record_shot(
    KingdomsFrame& frame,
    const oa::present::scene::MeshModel& model,
    const KingdomsPoint& point,
    const oa::present::scene::Turn& turn,
    uint8_t colour_set
) {
    if (!model.model || model.objects.empty())
        return;
    ProjectileDraw shot{};
    shot.body = {&model.model->objects.front(), model.objects.front(), turn};
    shot.position = {
        from_camera(point.x, frame.view.camera_x),
        point.y,
        from_camera(point.z, frame.view.camera_y)
    };
    shot.colour_set = colour_set;
    frame.draws.push_back({DrawKind::projectile, static_cast<uint32_t>(frame.projectiles.size())});
    frame.projectiles.push_back(shot);
}

} // namespace oa::kingdoms::present::scene
