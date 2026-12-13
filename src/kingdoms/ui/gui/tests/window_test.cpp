// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog construction, pointer hits, and a frame-slot string. These routines have no body yet.

#include "oa/kingdoms/ui/gui/window.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "Dialog::construct",
    "gui_is_hit_or_manager",
    "gui_set_slot_string",
};

} // namespace

void check_window() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_window();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_expected / sizeof k_expected[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_expected[i]);
    }
}
