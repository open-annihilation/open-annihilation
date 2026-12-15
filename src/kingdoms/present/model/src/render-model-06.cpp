// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

namespace oa::kingdoms::present::model {

void render_store_object_angles(
    KingdomsModelObject&, KingdomsModelPiece&, const KingdomsUnit&
) noexcept {
    not_implemented(__func__);
}

std::span<const std::string_view> pieces_not_implemented() noexcept {
    static constexpr std::string_view names[] = {
        "render_alloc_model_object_state",
        "render_build_unit_object_state",
        "render_free_model_object_state",
        "render_build_object_rotation",
        "render_link_piece_tree",
        "render_restore_piece_points",
        "render_store_object_angles",
        "render_transform_piece",
        "render_stamp_piece",
    };
    return names;
}

} // namespace oa::kingdoms::present::model
