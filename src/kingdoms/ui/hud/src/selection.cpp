// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle view frame, the health bar and the selection redraw. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/selection.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_refresh_ingame_desktop", // Draws the battle view frame, including Game Time.
    "ui_hud_refresh_selection",      // Redraws the current selection.
    "ui_hud_draw_selection_plate",   // Draws a unit's health bar.
    "ui_hud_pose_unit_model",        // Draws the selection ring around the selected unit.
};

} // namespace

std::span<const std::string_view> not_implemented_selection() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
