// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/model.hpp"

#include "oa/base/game_math.hpp"
#include "oa/formats/objects3d/model_order.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"

#include <utility>
#include <vector>

namespace oa::kingdoms::present::model {
namespace {

using core::require_hook;

/// Adds two signed 16.16 values with wrap at 32 bits.
int32_t add_fixed(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

} // namespace

int32_t render_average_face_vertex(
    const formats::objects3d::Object& piece, const formats::objects3d::Primitive& face
) noexcept {
    return formats::objects3d::mean_vertex_y(piece.vertices, face.vertex_indices);
}

void render_sort_piece_faces(
    KingdomsModelNode& node,
    std::span<KingdomsModelFace> faces,
    const formats::objects3d::Object& source,
    std::span<uint32_t> order
) {
    if (faces.size() != source.primitives.size() ||
        faces.size() != static_cast<uint32_t>(node.face_count) ||
        (!order.empty() && order.size() != faces.size()))
        not_implemented("piece face count");

    // Heights depend only on the source vertices. Keep them with the loaded
    // faces, leaving the decoded piece and its corner lists in file order.
    std::vector<int32_t> heights;
    heights.reserve(faces.size());
    for (const auto& face : source.primitives)
        heights.push_back(render_average_face_vertex(source, face));

    const bool selected = oa::present::model_pipeline::sort_piece_faces(
        heights, node.selection_face, [&](uint32_t a, uint32_t b) {
            std::swap(faces[a], faces[b]);
            if (!order.empty())
                std::swap(order[a], order[b]);
        }
    );
    if (selected)
        node.selection_face = selection_slot;
}

int32_t render_pick_model_piece(
    const KingdomsUnit& unit, const KingdomsPoint& point, const ModelPickHooks& hooks
) {
    if (point.y < unit.pos_y)
        return 0;

    const auto* cached = hooks.cached_definition;
    auto* loaded = cached ? nullptr
                          : &require_hook(hooks.definition, "unit definition", not_implemented)(
                                hooks.context, unit.def
                            );
    const auto& active = cached ? *cached : loaded->def;
    if (point.y > add_fixed(unit.pos_y, active.extent_or_model))
        return 0;

    if (!active.model) {
        if (!loaded)
            not_implemented("cached unit model");
        auto& definition = loaded->def;
        require_hook(hooks.unlock, "unlock unit definitions", not_implemented)(hooks.context);
        const char* object = loaded->assets.object_name.c_str();
        const char* name = definition.object_name && *object ? object : definition.unitname;
        definition.model =
            require_hook(hooks.open_model, "open model", not_implemented)(hooks.context, name);
        const oa_ref32 root =
            require_hook(hooks.defs_load_unit_model, "defs_load_unit_model", not_implemented)(
                hooks.context, definition
            );
        definition.extent_or_model =
            require_hook(hooks.render_max_piece_extent, "render_max_piece_extent", not_implemented)(
                hooks.context, root
            );
    }

    const auto& node =
        require_hook(hooks.node, "model node", not_implemented)(hooks.context, active.model);
    if (node.selection_face < 0)
        return 0;

    const auto* faces =
        require_hook(hooks.faces, "model faces", not_implemented)(hooks.context, node.faces);
    const oa_ref32 indices = faces[node.selection_face].vertex_indices;
    const auto index = require_hook(hooks.index, "face index", not_implemented);
    const auto vertex_at = require_hook(hooks.vertex, "model vertex", not_implemented);

    constexpr int32_t corners = 4;
    constexpr int32_t fractional_bits = 16;
    core::PicturePoint quad[corners]{};
    int32_t corner = corners;
    for (auto& position : quad) {
        const uint16_t selected = index(hooks.context, indices, --corner);
        const auto& vertex = vertex_at(hooks.context, node.vertices, selected);
        int32_t x = vertex.x;
        int32_t z = vertex.z;
        oa::base::game_math::rotate_xz(static_cast<int16_t>(unit.heading), &x, &z);
        position = {
            add_fixed(x, unit.pos_x) >> fractional_bits, add_fixed(z, unit.pos_z) >> fractional_bits
        };
    }
    return core::render_point_in_polygon(
        quad, corners, point.x >> fractional_bits, point.z >> fractional_bits
    );
}

std::span<const std::string_view> faces_not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::model
