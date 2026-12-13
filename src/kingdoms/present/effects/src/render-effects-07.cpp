// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wake and smoke on a unit, the piece-effect dispatch, lightning subdivision, and the flame, hail
// and circle draws. These routines have no body yet.

#include "oa/kingdoms/present/effects/render_effects_07.hpp"

namespace oa::kingdoms::present::effects {
namespace {

constexpr std::string_view k_pending[] = {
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

} // namespace

std::span<const std::string_view> not_implemented_render_effects_07() noexcept {
    return std::span<const std::string_view>(k_pending, 10);
}

} // namespace oa::kingdoms::present::effects
