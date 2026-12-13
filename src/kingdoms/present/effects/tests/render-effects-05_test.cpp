// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wake pixels, flame and smoke puffs, falling spray and damage flames. The registered names are the
// ones with no body yet.

#include "oa/kingdoms/present/effects.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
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

void check_listed_names() {
    const auto listed = oa::kingdoms::present::effects::not_implemented_render_effects_05();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(listed.size() == 19);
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
