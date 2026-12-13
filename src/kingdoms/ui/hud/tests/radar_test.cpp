// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Radar blob and overlay span fill.

#include "oa/kingdoms/ui/hud/radar.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "render_plot_radar_blob",
        "ui_hud_overlay_span_edge",
        "ui_hud_build_overlay_span",
        "ui_hud_overlay_span_case",
        "ui_hud_project_overlay_span",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_radar();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
