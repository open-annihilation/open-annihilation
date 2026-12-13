// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bottom bar, unit card and the desktop that holds them.

#include "oa/kingdoms/ui/hud/unit_card.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_set_weapon_buttons",
        "BottomBar::construct",
        "ui_hud_place_unit_bars",
        "ui_hud_update_unit_info_text",
        "ui_hud_fill_selected_unit_card",
        "ui_hud_fill_unit_bars",
        "ui_hud_query_desktop_child",
        "ui_hud_find_group_box",
        "ui_hud_query_desktop_layer",
        "ui_hud_load_ingame_desktop",
        "ui_hud_query_desktop_slot",
        "ui_hud_load_unit_info_art",
        "ui_hud_open_unit_info",
        "ui_hud_format_motion_stats",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_unit_card();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
