// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint cells, contour spans and the end-of-match banner.

#include "oa/kingdoms/ui/hud/footprints.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_draw_footprint_cells",
        "ui_hud_walk_cell_row",
        "ui_hud_trace_cell_span",
        "ui_hud_draw_polygon_hack",
        "ui_hud_pick_end_banner",
        "ui_hud_query_desktop_page",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_footprints();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
