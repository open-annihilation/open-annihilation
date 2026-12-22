// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/present/model_pipeline.hpp"

#include <cstddef>

namespace oa::kingdoms::present::model {
namespace {

namespace frame = oa::present::scene;

/// Describes one packed face: its own colour, the one picture it shows or the
/// sequence it runs through.
frame::MeshFace prepare_face(
    ModelCache& cache,
    PreparedMesh& mesh,
    const KingdomsModelFace& packed,
    oa_ref32 cursor_link,
    uint32_t primitive
) {
    frame::MeshFace face{};
    face.primitive = primitive;
    face.color = static_cast<uint8_t>(packed.colour_index);
    if (packed.flags & frame::face_colored) {
        face.flags = frame::face_colored;
        return face;
    }
    face.flags = packed.flags & (frame::face_animated | frame::face_team);
    if (!(face.flags & frame::face_animated)) {
        if (const auto link = packed.texture.source.name_or_picture)
            face.picture = face_pictures(cache, link).data();
        return face;
    }
    face.sequence = face_pictures(cache, packed.texture.animation.sequence);
    if (!(face.flags & frame::face_team))
        face.cursor = &mesh.running.emplace_back(RunningTexture{cursor_link}).cursor;
    return face;
}

} // namespace

void prepare_mesh_model(ModelCache& cache, oa_ref32 root) {
    auto& geometry = cache.models.at(root);
    const auto& source = geometry.source;
    if (!source.model)
        not_implemented("model without its source");
    const auto& objects = source.model->objects;
    auto& mesh = geometry.mesh;
    mesh = {};
    std::size_t count = 0;
    for (const auto& object : objects)
        count += object.primitives.size();
    // The objects' spans point into the list, so it is never moved.
    mesh.faces.reserve(count);
    const auto hooks = geometry.pieces();
    // The reader numbers a piece, its child tree and its sibling tree.
    std::vector<oa_ref32> pending{root};
    while (!pending.empty()) {
        const auto link = pending.back();
        pending.pop_back();
        const auto& node = hooks.node(hooks.context, link);
        for (const auto next : {node.sibling, node.child})
            if (next)
                pending.push_back(next);
        const auto& order = source.order.at(mesh.objects.size());
        const auto packed = geometry.faces(node);
        const auto first = mesh.faces.size();
        for (std::size_t i = 0; i < packed.size(); ++i)
            mesh.faces.push_back(prepare_face(
                cache,
                mesh,
                packed[i],
                node.faces +
                    static_cast<oa_ref32>(
                        i * sizeof(KingdomsModelFace) + offsetof(KingdomsModelFace, texture)
                    ),
                order.at(i)
            ));
        mesh.object_of.emplace(link, static_cast<uint32_t>(mesh.objects.size()));
        mesh.objects.push_back(
            {std::span(mesh.faces).subspan(first),
             node.selection_face != no_selection_face && !packed.empty()}
        );
    }
    if (mesh.objects.size() != objects.size())
        not_implemented("model piece count");
    mesh.model = {source.model.get(), source.model, mesh.objects};
    sync_mesh_cursors(cache);
}

void pose_mesh(
    const ModelView& state,
    const LoadedGeometry& geometry,
    std::vector<frame::MeshPiece>& pieces,
    std::vector<frame::FixedPoint>& points
) {
    const auto& mesh = geometry.mesh;
    if (!mesh.model.model)
        not_implemented("model not prepared to be recorded");
    std::size_t total = 0;
    for (const auto& object : mesh.model.model->objects)
        total += object.vertices.size();
    points.reserve(total);
    constexpr uint16_t shown = frame::piece_visible | frame::piece_cached | frame::piece_lit;
    for (int32_t i = 0; i < state.object.piece_count; ++i) {
        const auto& piece = state.piece_at(static_cast<std::size_t>(i));
        const auto object = mesh.object_of.at(piece.model);
        const auto count = mesh.model.model->objects[object].vertices.size();
        const auto first = points.size();
        if (count > total - first)
            not_implemented("model posed twice in a buffer");
        if (count) {
            const auto* posed = state.vertices(piece.vertices, count);
            for (std::size_t at = 0; at < count; ++at)
                points.push_back({posed[at].x, posed[at].y, posed[at].z});
        }
        pieces.push_back(
            {object,
             static_cast<uint8_t>(piece.flags & shown),
             std::span(points).subspan(first, count)}
        );
    }
}

KingdomsModelPiece& ModelView::piece(oa_ref32 slot) const {
    if (state_)
        return state_->piece(slot);
    const auto offset = slot - first_;
    if (offset > storage_.size() || storage_.size() - offset < sizeof(KingdomsModelPiece))
        not_implemented("cached model piece");
    return *reinterpret_cast<KingdomsModelPiece*>(storage_.data() + offset);
}

KingdomsPoint* ModelView::vertices(oa_ref32 slot, size_t count) const {
    if (state_)
        return state_->points.at(slot).get();
    const auto offset = slot - first_;
    if (offset > storage_.size() || count > (storage_.size() - offset) / sizeof(KingdomsPoint))
        not_implemented("cached model vertices");
    return reinterpret_cast<KingdomsPoint*>(storage_.data() + offset);
}

KingdomsModelPiece& ModelView::piece_at(size_t index) const {
    if (state_)
        return state_->pieces.at(index);
    // A flying tree always starts with its root, followed by its copied descendants.
    return piece(object.root_piece + static_cast<oa_ref32>(index * sizeof(KingdomsModelPiece)));
}

void render_measure_model_layers(
    const SceneModel& model,
    core::PictureRect& first,
    core::PictureRect& second,
    int32_t detail,
    uint8_t shadow
) {
    namespace pipeline = oa::present::model_pipeline;
    pipeline::Bounds first_bounds(true), second_bounds(true);
    const auto& state = model.state;
    for (auto i = state.object.piece_count; i > 0;) {
        const auto& piece = state.piece_at(static_cast<size_t>(--i));
        if (!(piece.flags & 1))
            continue;
        if (!model.geometry.node)
            not_implemented("model node");
        const auto count = model.geometry.node(model.geometry.context, piece.model).vertex_count;
        if (count <= 0)
            continue;
        const auto* points = state.vertices(piece.vertices, static_cast<size_t>(count));
        auto& bounds = (piece.flags & 2) ? first_bounds : second_bounds;
        for (int32_t j = 0; j < count; ++j) {
            const auto vertex = project_model_vertex(points[j], detail, shadow != 0, false);
            bounds.extend(vertex.x, vertex.y);
        }
    }
    const auto finish = [](const pipeline::Bounds& bounds, core::PictureRect& rect) {
        rect = bounds.empty()
                   ? core::PictureRect{}
                   : core::PictureRect{
                         bounds.min_x - 2, bounds.min_y - 2, bounds.max_x + 2, bounds.max_y + 2
                     };
    };
    finish(first_bounds, first);
    finish(second_bounds, second);
}

void render_draw_side_model(ModelScene& scene, ModelView model) {
    if (!scene.side)
        not_implemented("model palette");
    if (!scene.draw)
        not_implemented("ui_hud_draw_overlay_scene");
    const auto& side = scene.side(scene.context, model.object.palette_slot);
    auto& display = scene.display;
    const auto alpha = display.alpha;
    const auto shade = display.shade;
    const auto blue = display.blue;
    display.shade = side.shade_file;
    display.blue = side.blue_file;
    display.alpha = side.alpha_file;
    scene.draw(scene.context, model);
    display.shade = shade;
    display.blue = blue;
    display.alpha = alpha;
    ++model.object.draw_count;
}

bool prepare_unit_models(ModelScene& scene, const KingdomsUnit& unit) {
    if (unit.carrier)
        return false;
    if (!scene.model)
        not_implemented("unit model");
    const auto rotate = [&](const KingdomsUnit& current) {
        auto instance = scene.model(scene.context, current.script_machine);
        render_build_object_rotation(instance.state, current, instance.geometry);
    };
    rotate(unit);
    auto link = unit.chain;
    while (link) {
        if (!scene.unit)
            not_implemented("attached unit");
        const auto& child = scene.unit(scene.context, link);
        if (!(child.flags & hidden_attachment))
            rotate(child);
        link = child.chain_next;
    }
    return true;
}

void render_draw_unit_models(ModelScene& scene, const KingdomsUnit& unit) {
    if (prepare_unit_models(scene, unit))
        render_draw_side_model(scene, scene.model(scene.context, unit.script_machine).state);
}

} // namespace oa::kingdoms::present::model
