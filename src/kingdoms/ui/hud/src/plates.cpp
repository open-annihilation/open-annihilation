// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Frames, plates, the scene node and the profile meters. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/plates.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_draw_rect_edge",      // Draws one edge of a rectangle.
    "ui_hud_draw_rect_frame",     // Draws a rectangle frame.
    "ui_hud_draw_debug_plate",    // Draws a debug plate.
    "ui_hud_draw_cell_quad",      // Fills one cell quad.
    "ui_hud_draw_scene_node",     // Draws one scene node.
    "ui_hud_draw_profile_meters", // Draws the profile meters.
    "ui_hud_format_tenths",       // Formats a value in tenths.
};

} // namespace

std::span<const std::string_view> not_implemented_plates() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
