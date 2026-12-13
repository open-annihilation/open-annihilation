// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wake pixels, flame and smoke puffs, falling spray and damage flames. These routines have no body
// yet.

#include "oa/kingdoms/present/effects/render_effects_05.hpp"

namespace oa::kingdoms::present::effects {
namespace {

constexpr std::string_view k_pending[] = {
    "render_step_particle_life",      "render_draw_flame_sprite",
    "render_fill_particle_record",    "render_splice_particle_records",
    "render_init_effect_node",        "render_spawn_nodes_along_segment",
    "render_draw_smoke_sprite",       "render_spawn_smoke",
    "render_step_falling_particle",   "render_store_two_vectors",
    "SprayEmitter::construct",        "SprayEmitter::destroy",
    "render_emit_on_random_heading",  "render_emit_scaled_heading",
    "render_init_splash_particle",    "render_drop_oldest_particles",
    "render_step_particle_transform", "render_init_spray_particle",
    "render_spawn_spray_variants",
};

} // namespace

std::span<const std::string_view> not_implemented_render_effects_05() noexcept {
    return std::span<const std::string_view>(k_pending, 19);
}

} // namespace oa::kingdoms::present::effects
