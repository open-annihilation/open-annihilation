// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build-button actions, the cursor holder and the radar picture widget.

#include "oa/kingdoms/ui/hud/battle_widgets.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_draw_world_line",
        "ui_hud_store_shade_pair",
        "ui_hud_copy_hover_unit_name",
        "RadarImage::construct",
        "RadarImage::class_name_is",
        "ui_hud_load_mission_radar",
        "ui_hud_load_saved_radar_image",
        "BuildButton::construct",
        "BuildButton::class_name_is",
        "ui_hud_build_button_press",
        "ui_hud_build_button_add",
        "ui_hud_build_button_subtract",
        "ui_hud_build_action",
        "ui_hud_close_overlay",
        "ui_hud_show_victory_text",
        "ui_hud_show_defeat_text",
        "ui_hud_destroy_desktop",
        "ui_hud_clear_low_byte",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_battle_widgets();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
