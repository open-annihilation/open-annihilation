// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

#include <limits>

namespace oa::kingdoms::present::model {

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
    constexpr auto low = std::numeric_limits<int32_t>::min();
    constexpr auto high = std::numeric_limits<int32_t>::max();
    first = second = {high, high, low, low};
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
        auto& rect = (piece.flags & 2) ? first : second;
        for (int32_t j = 0; j < count; ++j) {
            const auto [x, y, depth] = project_model_vertex(points[j], detail, shadow != 0, false);
            if (x < rect.x1)
                rect.x1 = x;
            if (y < rect.y1)
                rect.y1 = y;
            if (x > rect.x2)
                rect.x2 = x;
            if (y > rect.y2)
                rect.y2 = y;
        }
    }
    for (auto* rect : {&first, &second}) {
        if (rect->x1 == high)
            *rect = {};
        else {
            rect->x1 -= 2;
            rect->y1 -= 2;
            rect->x2 += 2;
            rect->y2 += 2;
        }
    }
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
