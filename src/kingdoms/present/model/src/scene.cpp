// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/formats/objects3d/model_order.hpp"
#include "oa/present/model_binding/replacements.hpp"
#include "oa/present/model_pipeline.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numeric>

namespace oa::kingdoms::present::model {
using oa::base::game_math::wrap_neg;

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

/// Describes one face of a model a graphics pack gives, before the pack's
/// own pictures: its colour, or the game's texture its primitive names.
frame::MeshFace drawn_face(
    ModelCache& cache,
    const PreparedMesh& loaded,
    const formats::objects3d::Primitive& primitive,
    uint32_t place
) {
    namespace pipeline = oa::present::model_pipeline;
    frame::MeshFace face{};
    face.primitive = place;
    face.color = static_cast<uint8_t>(primitive.color_index);
    if (primitive.texture_name.empty()) {
        if (primitive.is_colored)
            face.flags = frame::face_colored;
        return face;
    }
    const auto* found =
        pipeline::find_texture_sequence(cache.texture_index, primitive.texture_name);
    if (!found) {
        // A texture no archive has is filled, as the loaded model's faces are.
        constexpr uint8_t missing_texture = 255;
        face.color = missing_texture;
        face.flags = frame::face_colored;
        return face;
    }
    const auto pictures = face_pictures(cache, static_cast<oa_ref32>(found->link));
    switch (pipeline::classify_texture_binding(found->sequence->frames.size(), found->team)) {
    case pipeline::TextureBinding::empty:
        break;
    case pipeline::TextureBinding::single:
        face.picture = pictures.data();
        break;
    case pipeline::TextureBinding::team:
        face.sequence = pictures;
        face.flags = frame::face_animated | frame::face_team;
        break;
    case pipeline::TextureBinding::animated: {
        // It runs with the loaded model's own face of the same texture, whose
        // cursor the match steps. Without one it shows the first picture.
        const auto running = std::ranges::find_if(loaded.faces, [&](const frame::MeshFace& own) {
            return own.cursor != nullptr && own.sequence.data() == pictures.data();
        });
        if (running == loaded.faces.end()) {
            face.picture = pictures.data();
            break;
        }
        face.sequence = pictures;
        face.cursor = running->cursor;
        face.flags = frame::face_animated;
        break;
    }
    }
    return face;
}

/// Tells whether a model is painted (MeshModel::painted): most of what it
/// shows leans back from the south. The game's lodestones, its sacred fire
/// and their ruins do, all of them or nearly; of its other models a fifth.
bool is_painted(const formats::objects3d::Model& model) {
    double south = 0;
    double all = 0;
    for (const auto& object : model.objects)
        for (std::size_t face = 0; face < object.primitives.size(); ++face) {
            const auto& corners = object.primitives[face].vertex_indices;
            if (static_cast<int32_t>(face) == object.selection_primitive || corners.size() < 3)
                continue;
            // The face's area along each axis, in the file's axes: its z runs
            // north.
            std::array<double, 3> area{};
            for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                const auto& from = object.vertices.at(corners[corner]);
                const auto& to = object.vertices.at(corners[(corner + 1) % corners.size()]);
                const std::array<double, 3> a{double(from.x), double(from.y), double(from.z)};
                const std::array<double, 3> b{double(to.x), double(to.y), double(to.z)};
                for (std::size_t axis = 0; axis < area.size(); ++axis) {
                    const auto next = (axis + 1) % area.size();
                    const auto last = (axis + 2) % area.size();
                    area[axis] += a[next] * b[last] - a[last] * b[next];
                }
            }
            const double size = std::hypot(area[0], area[1], area[2]);
            all += size;
            constexpr double least = 0.02;
            if (std::abs(area[0]) < least * size && area[1] > least * size &&
                area[2] < -least * size)
                south += size;
        }
    return south * 2 > all;
}

/// Readies a drawn model's faces for one colour set (prepare_mesh_model).
void prepare_drawn_mesh(
    ModelCache& cache,
    const PreparedMesh& loaded,
    const std::shared_ptr<const formats::objects3d::Model>& drawn,
    uint8_t colour_set,
    oa::present::model_binding::Replacements& replacements,
    PreparedMesh& mesh
) {
    const auto& objects = drawn->objects;
    std::size_t count = 0;
    for (const auto& object : objects)
        count += object.primitives.size();
    // The objects' spans point into the lists, so neither is ever moved.
    mesh.faces.reserve(count);
    mesh.objects.reserve(objects.size());
    std::vector<int32_t> heights;
    std::vector<uint32_t> order;
    for (const auto& object : objects) {
        // No face of a drawn model is the one a unit is picked by.
        constexpr int32_t no_selection = -1;
        order.resize(object.primitives.size());
        std::iota(order.begin(), order.end(), 0U);
        heights.clear();
        for (const auto& primitive : object.primitives)
            heights.push_back(
                formats::objects3d::mean_vertex_y(object.vertices, primitive.vertex_indices)
            );
        oa::present::model_pipeline::sort_piece_faces(
            heights, no_selection, [&](uint32_t a, uint32_t b) { std::swap(order[a], order[b]); }
        );
        const auto first = mesh.faces.size();
        for (const uint32_t place : order)
            mesh.faces.push_back(drawn_face(cache, loaded, object.primitives[place], place));
        mesh.objects.push_back({std::span(mesh.faces).subspan(first), false});
    }
    mesh.object_of = loaded.object_of;
    mesh.model = {drawn.get(), drawn, mesh.objects, false, is_painted(*drawn)};
    std::size_t first = 0;
    for (std::size_t object = 0; object < mesh.objects.size(); ++object) {
        const auto faces = std::span(mesh.faces).subspan(first, mesh.objects[object].faces.size());
        if (!replacements.dress(mesh.model, object, faces, colour_set))
            break;
        first += faces.size();
    }
}

/// Copies a posed model's pieces and points into a recorded frame.
void copy_pose(
    const ModelView& state,
    const PreparedMesh& mesh,
    std::vector<frame::MeshPiece>& pieces,
    std::vector<frame::FixedPoint>& points
) {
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

/// Tells whether a unit's piece is placed, shown and linked as its copy in a
/// drawn pose is. Where the copy's points lie, and its stamp, are its own.
bool same_placing(const KingdomsModelPiece& live, const KingdomsModelPiece& kept) noexcept {
    return live.model == kept.model && live.offset.x == kept.offset.x &&
           live.offset.y == kept.offset.y && live.offset.z == kept.offset.z &&
           live.pitch == kept.pitch && live.heading == kept.heading && live.bank == kept.bank &&
           live.vertices == kept.vertices && live.flags == kept.flags &&
           live.sibling == kept.sibling && live.child == kept.child && live.parent == kept.parent;
}

} // namespace

PieceHooks DrawnGeometry::pieces() noexcept {
    PieceHooks hooks{};
    hooks.context = this;
    hooks.node = [](void* context, oa_ref32 link) -> const KingdomsModelNode& {
        return static_cast<DrawnGeometry*>(context)->nodes.at(link);
    };
    hooks.vertices = [](void* context, oa_ref32 link) -> const KingdomsPoint* {
        return static_cast<DrawnGeometry*>(context)->points.at(link).data();
    };
    return hooks;
}

DrawnGeometry& prepare_mesh_model(
    ModelCache& cache,
    oa_ref32 root,
    const std::shared_ptr<const formats::objects3d::Model>& drawn,
    uint8_t colour_set,
    oa::present::model_binding::Replacements& replacements
) {
    auto& geometry = cache.models.at(root);
    const auto& loaded = geometry.mesh;
    if (!loaded.model.model || !drawn || drawn->objects.size() != loaded.objects.size())
        not_implemented("model drawn in place of one not prepared");
    auto kept = std::ranges::find_if(geometry.drawn, [&](const DrawnGeometry& made) {
        return made.model == drawn;
    });
    if (kept == geometry.drawn.end()) {
        kept = geometry.drawn.emplace(geometry.drawn.end());
        kept->model = drawn;
        const auto hooks = geometry.pieces();
        for (const auto& [link, object] : loaded.object_of) {
            KingdomsModelNode node = hooks.node(hooks.context, link);
            auto& points = kept->points[link];
            // The game turns a model half way round after loading it; the
            // pack's points are stored as the file's are.
            for (const auto& point : drawn->objects[object].vertices)
                points.push_back({wrap_neg(point.x), point.y, wrap_neg(point.z)});
            node.vertex_count = static_cast<int32_t>(points.size());
            node.vertices = link;
            node.face_count = 0;
            node.faces = 0;
            node.selection_face = no_selection_face;
            kept->nodes.emplace(link, node);
        }
    }
    if (!kept->meshes.contains(colour_set))
        prepare_drawn_mesh(
            cache, loaded, drawn, colour_set, replacements, kept->meshes[colour_set]
        );
    return *kept;
}

void pose_drawn_model(
    const ModelState& live, DrawnGeometry& drawn, std::unique_ptr<DrawnPose>& pose
) {
    const auto& object = live.object;
    bool changed = !pose || pose->geometry != &drawn || pose->state.reference != live.reference ||
                   pose->state.pieces.size() != live.pieces.size();
    if (changed) {
        pose = std::make_unique<DrawnPose>();
        pose->geometry = &drawn;
        pose->state.reference = live.reference;
    }
    auto& state = pose->state;
    changed = changed || state.object.pitch != object.pitch ||
              state.object.heading != object.heading || state.object.bank != object.bank ||
              state.object.root_piece != object.root_piece ||
              state.object.piece_count != object.piece_count;
    for (std::size_t i = 0; !changed && i < live.pieces.size(); ++i)
        changed = !same_placing(live.pieces[i], state.pieces[i]);
    if (!changed)
        return;
    pose->covered = {};
    state.pieces = live.pieces;
    for (auto& piece : state.pieces) {
        piece.transform_stamp = 0;
        const auto count = drawn.nodes.at(piece.model).vertex_count;
        auto& held = pose->counts[piece.vertices];
        auto& points = state.points[piece.vertices];
        if (!points || held != count) {
            points = std::make_unique<KingdomsPoint[]>(static_cast<std::size_t>(count));
            held = count;
        }
    }
    state.object.piece_count = object.piece_count;
    state.object.root_piece = object.root_piece;
    state.object.pitch = object.pitch;
    state.object.heading = object.heading;
    state.object.bank = object.bank;
    state.object.transform_dirty = 1;
    // The unit's own model already holds the angles the unit has turned to.
    KingdomsUnit turned{};
    turned.pitch = static_cast<uint16_t>(object.pitch);
    turned.heading = static_cast<uint16_t>(object.heading);
    turned.bank = static_cast<uint16_t>(object.bank);
    render_build_object_rotation(state, turned, drawn.pieces());
}

const oa::present::model_pipeline::ModelCover& cover_drawn_model(
    const ModelState& live, DrawnGeometry& drawn, std::unique_ptr<DrawnPose>& pose, bool shadow
) {
    pose_drawn_model(live, drawn, pose);
    auto& cover = pose->covers[shadow];
    if (pose->covered[shadow])
        return cover;
    if (drawn.meshes.empty())
        not_implemented("cover of a model not prepared to be recorded");
    // The pieces are the same for every set of colours.
    const auto& mesh = drawn.meshes.begin()->second;
    std::vector<frame::MeshPiece> pieces;
    std::vector<frame::FixedPoint> points;
    copy_pose(ModelView{pose->state}, mesh, pieces, points);
    // The game's cached layer holds the shown pieces marked for it, and its
    // shadow those of them marked to cast one.
    constexpr uint16_t casts_shadow = 8;
    const uint16_t wanted = static_cast<uint16_t>(
        frame::piece_visible | frame::piece_cached | (shadow ? casts_shadow : 0)
    );
    for (std::size_t i = 0; i < pieces.size(); ++i)
        if ((ModelView{pose->state}.piece_at(i).flags & wanted) != wanted)
            pieces[i].flags = 0;
    cover = oa::present::model_pipeline::cover_model(mesh.model, pieces, shadow);
    pose->covered[shadow] = true;
    return cover;
}

void pose_mesh(
    const ModelState& live,
    DrawnGeometry& drawn,
    uint8_t colour_set,
    std::unique_ptr<DrawnPose>& pose,
    std::vector<frame::MeshPiece>& pieces,
    std::vector<frame::FixedPoint>& points
) {
    pose_drawn_model(live, drawn, pose);
    copy_pose(ModelView{pose->state}, drawn.meshes.at(colour_set), pieces, points);
}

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
    mesh.model = {source.model.get(), source.model, mesh.objects, false, is_painted(*source.model)};
    sync_mesh_cursors(cache);
}

void pose_mesh(
    const ModelView& state,
    const LoadedGeometry& geometry,
    std::vector<frame::MeshPiece>& pieces,
    std::vector<frame::FixedPoint>& points
) {
    copy_pose(state, geometry.mesh, pieces, points);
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

bool visit_posed_units(
    const ModelScene& scene,
    const KingdomsUnit& unit,
    void* context,
    void (*visit)(void* context, const KingdomsUnit& unit)
) {
    if (unit.carrier)
        return false;
    visit(context, unit);
    auto link = unit.chain;
    while (link) {
        if (!scene.unit)
            not_implemented("attached unit");
        const auto& child = scene.unit(scene.context, link);
        if (!(child.flags & hidden_attachment))
            visit(context, child);
        link = child.chain_next;
    }
    return true;
}

bool prepare_unit_models(ModelScene& scene, const KingdomsUnit& unit) {
    return visit_posed_units(scene, unit, &scene, [](void* owner, const KingdomsUnit& current) {
        auto& drawn = *static_cast<ModelScene*>(owner);
        if (!drawn.model)
            not_implemented("unit model");
        auto instance = drawn.model(drawn.context, current.script_machine);
        render_build_object_rotation(instance.state, current, instance.geometry);
    });
}

void render_draw_unit_models(ModelScene& scene, const KingdomsUnit& unit) {
    if (prepare_unit_models(scene, unit))
        render_draw_side_model(scene, scene.model(scene.context, unit.script_machine).state);
}

} // namespace oa::kingdoms::present::model
