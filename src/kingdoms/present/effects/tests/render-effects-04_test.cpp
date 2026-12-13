// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The world-effect list, explosion sequences, effect pieces drawn on a unit, and the build-energy
// particles. The registered names are the ones with no body yet.

#include "oa/kingdoms/present/effects.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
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

void check_listed_names() {
    const auto listed = oa::kingdoms::present::effects::not_implemented_render_effects_04();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(listed.size() == 21);
    OA_CHECK(listed.size() == std::size(k_expected));
    for (std::size_t i = 0; i < listed.size() && i < std::size(k_expected); ++i) {
        std::fwrite(listed[i].data(), 1, listed[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(listed[i] == k_expected[i]);
    }
}

} // namespace

int main() {
    check_listed_names();
    return oa::test::check_exit_status();
}
