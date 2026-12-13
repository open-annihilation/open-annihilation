// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ListBox, SingleEdit. These routines have no body yet.

#include "oa/kingdoms/ui/gui/list_edit.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "gui_select_list_index",
    "gui_first_child_hit",
    "ListBox::on_key",
    "gui_write_widget_type_and_fields",
    "gui_draw_inset_centered",
    "SingleEdit::focus_byte",
};

} // namespace

void check_list_edit() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_list_edit();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
