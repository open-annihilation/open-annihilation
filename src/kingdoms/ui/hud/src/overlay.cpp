// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Overlay mesh, composite buffer and submitted quads. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/overlay.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_submit_overlay_quad",   // Submits one overlay quad.
    "ui_hud_bind_composite_buffer", // Creates the composite buffer the overlay draws into.
    "ui_hud_draw_overlay_layer",    // Draws one overlay layer.
    "ui_hud_draw_overlay_scene",    // Draws the overlay scene.
    "ui_hud_build_overlay_mesh",    // Builds the overlay mesh for the current view.
};

} // namespace

std::span<const std::string_view> not_implemented_overlay() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
