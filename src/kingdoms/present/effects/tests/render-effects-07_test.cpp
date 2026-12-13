// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wake and smoke on a unit, the piece-effect dispatch, lightning subdivision, and the flame, hail
// and circle draws. The registered names are the ones with no body yet.

#include "oa/kingdoms/present/effects.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "render_make_fx_list",
    "render_construct_particle_emitter",
    "render_submit_point_batch",
    "render_draw_sprite_list",
    "render_blit_particle_frame",
    "render_emit_piece_fx",
    "render_subdivide_lightning",
    "render_draw_flame_frames",
    "render_draw_list_frames",
    "render_draw_sequence_frames",
};

void check_listed_names() {
    const auto listed = oa::kingdoms::present::effects::not_implemented_render_effects_07();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(listed.size() == 10);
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
