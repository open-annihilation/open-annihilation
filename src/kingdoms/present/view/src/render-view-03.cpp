// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/view/projection.hpp"

namespace oa::kingdoms::present::view {

std::span<const std::string_view> projection_not_implemented() noexcept {
    static constexpr std::string_view names[] = {
        "render_point_batch_visible",
        "render_spray_point_visible",
        "render_particle_point_visible",
        "render_blit_world_sprite",
        "render_blit_keyed_sprite",
        "render_blit_timed_sprite",
        "render_project_unit_quad",
        "render_write_tiled_bmp",
        "render_pick_hovered_feature",
        "render_draw_due_sprite",
    };
    return names;
}

} // namespace oa::kingdoms::present::view
