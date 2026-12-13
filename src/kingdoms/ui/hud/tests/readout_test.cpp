// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Debug readouts and the selected model.

#include "oa/kingdoms/ui/hud/readout.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_format_path_debug",
        "ui_hud_format_unit_debug",
        "ui_hud_format_bandwidth",
        "ui_hud_format_side_debug",
        "ui_hud_draw_selected_model",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_readout();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
