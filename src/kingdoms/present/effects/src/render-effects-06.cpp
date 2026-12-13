// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hail and circle particles, the spray and visible-particle draws, the effect grid, and effect
// copies. These routines have no body yet.

#include "oa/kingdoms/present/effects/render_effects_06.hpp"

namespace oa::kingdoms::present::effects {
namespace {

constexpr std::string_view k_pending[] = {
    "render_free_spray_variant_tables",
    "render_step_particle_gravity",
    "render_init_particle_animation",
    "render_spawn_velocity_burst",
    "render_add_particle_velocity",
    "render_init_list_particle",
    "render_fill_emitter_to_cap",
    "render_destroy_smoke_and_spray_emitters",
    "render_step_smoke_emitter",
    "render_draw_spray_particles",
    "render_draw_visible_particles",
    "render_displace_midpoint_grid",
    "render_stamp_effect_line",
    "render_release_effect_texture",
    "render_read_effect_color_keys",
    "render_construct_capped_effect",
    "render_copy_effect",
    "render_destroy_effect",
    "render_diffuse_particle_grid",
    "render_xform_and_flag",
    "render_sample_two_ranges",
};

} // namespace

std::span<const std::string_view> not_implemented_render_effects_06() noexcept {
    return std::span<const std::string_view>(k_pending, 21);
}

} // namespace oa::kingdoms::present::effects
