// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The world-effect list, explosion sequences, effect pieces drawn on a unit, and the build-energy
// particles. These routines have no body yet.

#include "oa/kingdoms/present/effects/render_effects_04.hpp"

namespace oa::kingdoms::present::effects {
namespace {

constexpr std::string_view k_pending[] = {
    "render_clear_effects_while_loading",
    "render_clear_effects_on_leave",
    "render_advance_effect_nodes",
    "render_tick_anim_plays",
    "render_init_effect_pool",
    "render_pop_effect_freelist",
    "render_spawn_world_effect",
    "render_expire_effect_nodes",
    "render_create_effect_manager",
    "render_destroy_effect_manager",
    "render_forward_spawn_effect",
    "render_free_explosion_classes",
    "render_random_explosion_sequence",
    "render_draw_effect_list",
    "render_spawn_unit_effect",
    "render_draw_sprite_ring",
    "render_draw_effect_pieces",
    "render_emit_side_particle_burst",
    "render_step_build_energy_frame",
    "render_init_particle_velocity",
    "render_spawn_particles_on_headings",
};

} // namespace

std::span<const std::string_view> not_implemented_render_effects_04() noexcept {
    return std::span<const std::string_view>(k_pending, 21);
}

} // namespace oa::kingdoms::present::effects
