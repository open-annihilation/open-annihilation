// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint cells, contour spans and the scroll gate. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/footprints.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_draw_footprint_cells", // Draws the cell overlay in the camera window.
    "ui_hud_walk_cell_row",        // Contours of one terrain cell.
    "ui_hud_trace_cell_span",      // One contour span along a cell edge.
    "ui_hud_pick_end_banner",      // Whether only the game's own windows are open.
    "ui_hud_query_desktop_page",   // The command summary on the in-game desktop.
};

} // namespace

std::span<const std::string_view> not_implemented_footprints() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
