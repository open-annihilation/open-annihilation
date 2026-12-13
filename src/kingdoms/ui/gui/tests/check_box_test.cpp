// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// CheckBox. These routines have no body yet.

#include "oa/kingdoms/ui/gui/check_box.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "CheckBox::set_four_frames",
    "CheckBox::set_state_texts",
    "CheckBox::right_double",
    "CheckBox::load_from_stream",
    "CheckBox::write_to_stream",
};

} // namespace

void check_check_box() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_check_box();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
