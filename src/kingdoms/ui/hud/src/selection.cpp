// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop refresh, the selection plate and the magic-death mark. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/selection.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_refresh_ingame_desktop", // Refreshes the desktop text and the bottom bar.
    "ui_hud_refresh_selection",      // Redraws the current selection.
    "ui_hud_draw_selection_plate",   // Draws the plate under the selection.
    "ui_hud_pose_unit_model",        // Poses the unit model for the selection view.
    "ui_hud_mark_magic_death",       // Draws the magic-death mark.
};

} // namespace

std::span<const std::string_view> not_implemented_selection() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
