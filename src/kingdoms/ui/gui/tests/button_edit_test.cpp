// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window, SingleEdit, PageControl, and others. These routines have no body yet.

#include "oa/kingdoms/ui/gui/button_edit.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "Window::create",
    "SingleEdit::create",
    "PageControl::create",
    "SButton::construct",
    "SButton::load_from_stream",
    "SButton::write_to_stream",
    "StageBtn::construct",
    "StageBtn::save_state",
    "EditBox::construct",
    "EditBox::destroy",
    "EditBox::state_index_for_name",
    "EditBox::state_name",
    "EditBox::load_from_stream",
    "EditBox::write_to_stream",
};

} // namespace

void check_button_edit() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_button_edit();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
