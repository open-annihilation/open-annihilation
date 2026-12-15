// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"

namespace oa::kingdoms::present::model {
namespace {

/// Requires a binding only on paths that use it.
template <typename Operation>
Operation required(Operation operation, const char* name) {
    if (!operation)
        not_implemented(name);
    return operation;
}

/// Adds two signed 16.16 values with wrap at 32 bits.
int32_t add_fixed(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

} // namespace

int32_t render_pick_model_piece(
    const KingdomsUnit& unit, const KingdomsPoint& point, const ModelPickHooks& hooks
) {
    if (point.y < unit.pos_y)
        return 0;

    auto& loaded = required(hooks.definition, "unit definition")(hooks.context, unit.def);
    auto& definition = loaded.def;
    if (point.y > add_fixed(unit.pos_y, definition.extent_or_model))
        return 0;

    if (!definition.model) {
        required(hooks.unlock, "unlock unit definitions")(hooks.context);
        const char* object = loaded.assets.object_name.c_str();
        const char* name = definition.object_name && *object ? object : definition.unitname;
        definition.model = required(hooks.open_model, "open model")(hooks.context, name);
        const oa_ref32 root =
            required(hooks.defs_load_unit_model, "defs_load_unit_model")(hooks.context, definition);
        definition.extent_or_model =
            required(hooks.render_max_piece_extent, "render_max_piece_extent")(hooks.context, root);
    }

    const auto& node = required(hooks.node, "model node")(hooks.context, definition.model);
    if (node.selection_face < 0)
        return 0;

    const auto* faces = required(hooks.faces, "model faces")(hooks.context, node.faces);
    const oa_ref32 indices = faces[node.selection_face].vertex_indices;
    const auto index = required(hooks.index, "face index");
    const auto vertex_at = required(hooks.vertex, "model vertex");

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
    static constexpr std::string_view names[] = {
        "render_average_face_vertex",
        "render_sort_piece_faces",
    };
    return names;
}

} // namespace oa::kingdoms::present::model
