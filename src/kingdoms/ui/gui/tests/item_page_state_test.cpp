// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Disabled controls and notify ids. These routines have no body yet.

#include "oa/kingdoms/ui/gui/item_page_state.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "gui_is_disabled",
    "gui_has_notify_id",
};

} // namespace

void check_item_page_state() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_item_page_state();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_expected / sizeof k_expected[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_expected[i]);
    }
}
