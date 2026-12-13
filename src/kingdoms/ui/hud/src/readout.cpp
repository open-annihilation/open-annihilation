// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Debug readouts and the selected model. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/readout.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_format_path_debug",   // Formats the path-search readout.
    "ui_hud_format_unit_debug",   // Formats the unit readout.
    "ui_hud_format_bandwidth",    // Formats the receive and send rates.
    "ui_hud_format_side_debug",   // Formats the side readout.
    "ui_hud_draw_selected_model", // Draws the selected unit's model.
};

} // namespace

std::span<const std::string_view> not_implemented_readout() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
