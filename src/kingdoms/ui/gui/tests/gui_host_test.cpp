// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms_UI. These routines have no body yet.

#include "oa/kingdoms/ui/gui/gui_host.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "gui_label_activity_level",
    "Kingdoms_UI::destroy",
};

} // namespace

void check_gui_host() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_gui_host();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
