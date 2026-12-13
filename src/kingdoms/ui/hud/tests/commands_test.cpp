// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build menu, command buttons and the progress readout.

#include "oa/kingdoms/ui/hud/commands.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_query_desktop_panel",
        "ui_hud_query_desktop",
        "ui_hud_find_progress_bar",
        "ui_hud_find_progress",
        "ui_hud_find_progress_widget",
        "ui_hud_load_build_buttons",
        "ui_hud_close_build_menu",
        "ui_hud_refresh_build_menu",
        "ui_hud_merge_selected_orders",
        "ui_hud_build_command_menu",
        "ui_hud_set_unit_menu_help",
        "ui_hud_sync_patrol_buttons",
        "ui_hud_sync_command_buttons",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_commands();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
