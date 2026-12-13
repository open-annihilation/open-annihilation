// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Debug readouts, the builder probe and the drag rectangle. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/readout.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_format_path_debug",   // Formats the path-search readout.
    "ui_hud_format_unit_debug",   // Formats the unit readout.
    "ui_hud_format_side_debug",   // Draws the Unit Builder Probe panel.
    "ui_hud_draw_selected_model", // Draws the drag rectangle or the build ghost.
};

} // namespace

std::span<const std::string_view> not_implemented_readout() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
