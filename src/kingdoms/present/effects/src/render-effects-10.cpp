// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lightning along a shot and around a unit. These routines have no body yet.

#include "oa/kingdoms/present/effects/render_effects_10.hpp"

namespace oa::kingdoms::present::effects {
namespace {

constexpr std::string_view k_pending[] = {
    "render_draw_lightning",
    "render_draw_textured_beam",
    "render_draw_mind_control_lightning",
    "render_draw_freeze_lightning",
};

} // namespace

std::span<const std::string_view> not_implemented_render_effects_10() noexcept {
    return std::span<const std::string_view>(k_pending, 4);
}

} // namespace oa::kingdoms::present::effects
