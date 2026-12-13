// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Radar blob and overlay span fill. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/radar.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "render_plot_radar_blob",      // Plots one radar blob into the picture.
    "ui_hud_overlay_span_edge",    // Clips one span and writes its pixels.
    "ui_hud_build_overlay_span",   // Fills a textured overlay polygon from the span table.
    "ui_hud_overlay_span_case",    // Writes one power-of-two overlay span.
    "ui_hud_project_overlay_span", // Fills a solid overlay polygon from the span table.
};

} // namespace

std::span<const std::string_view> not_implemented_radar() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
