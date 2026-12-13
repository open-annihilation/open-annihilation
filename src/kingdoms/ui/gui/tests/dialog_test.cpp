// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Named screen-widget routines. These routines have no body yet.

#include "oa/kingdoms/ui/gui/dialog.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "gui_close_window",
    "gui_send_left_click",
    "gui_hit_test_children",
};

} // namespace

void check_dialog() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_dialog();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
