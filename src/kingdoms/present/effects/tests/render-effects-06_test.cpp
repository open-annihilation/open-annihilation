// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hail and circle particles, the spray and visible-particle draws, the effect grid, and effect
// copies. The registered names are the ones with no body yet.

#include "oa/kingdoms/present/effects.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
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

void check_listed_names() {
    const auto listed = oa::kingdoms::present::effects::not_implemented_render_effects_06();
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
