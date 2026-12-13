// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Frames, plates, the scene node and the profile meters.

#include "oa/kingdoms/ui/hud/plates.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_draw_rect_edge",
        "ui_hud_draw_rect_frame",
        "ui_hud_draw_debug_plate",
        "ui_hud_draw_cell_quad",
        "ui_hud_draw_scene_node",
        "ui_hud_draw_profile_meters",
        "ui_hud_format_tenths",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_plates();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
