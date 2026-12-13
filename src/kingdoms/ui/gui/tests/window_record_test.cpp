// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window. These routines have no body yet.

#include "oa/kingdoms/ui/gui/window_record.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "gui_sum_flagged_links",
    "gui_find_id_for_name",
    "gui_clear_brush",
    "gui_set_widget_cursor",
    "gui_set_widget_font",
    "gui_set_named_state_frame",
    "gui_set_named_state_text",
    "gui_set_widget_text",
    "gui_set_state_sample",
    "Window::load_from_stream",
};

} // namespace

void check_window_record() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_window_record();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
