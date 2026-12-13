// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop refresh, the selection plate and the magic-death mark.

#include "oa/kingdoms/ui/hud/selection.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_refresh_ingame_desktop",
        "ui_hud_refresh_selection",
        "ui_hud_draw_selection_plate",
        "ui_hud_pose_unit_model",
        "ui_hud_mark_magic_death",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_selection();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
