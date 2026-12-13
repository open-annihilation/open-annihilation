// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Button, RadioButton. These routines have no body yet.

#include "oa/kingdoms/ui/gui/desktop_buttons.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "Button::load_from_stream",
    "Button::write_to_stream",
    "gui_set_radio_frames",
    "gui_set_radio_text",
    "RadioButton::load_from_stream",
    "RadioButton::write_to_stream",
};

} // namespace

void check_desktop_buttons() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_desktop_buttons();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
