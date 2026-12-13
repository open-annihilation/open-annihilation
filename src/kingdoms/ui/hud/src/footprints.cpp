// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint cells, contour spans and the end-of-match banner. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/footprints.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_draw_footprint_cells", // Cells and marks in the camera window.
    "ui_hud_walk_cell_row",        // Contour samples around one cell.
    "ui_hud_trace_cell_span",      // One contour span along a cell edge.
    "ui_hud_draw_polygon_hack",    // Filled quad for a sloped cell.
    "ui_hud_pick_end_banner",      // Whether only an end-of-match banner is showing.
    "ui_hud_query_desktop_page",   // The desktop page for the current session.
};

} // namespace

std::span<const std::string_view> not_implemented_footprints() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
