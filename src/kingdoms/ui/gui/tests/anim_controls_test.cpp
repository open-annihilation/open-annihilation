// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Animated buttons and labels, and the user-chat row. These routines have no body yet.

#include "oa/kingdoms/ui/gui/anim_controls.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "gui_bind_user_chat",
    "AnimButton::construct",
    "AnimButton::construct",
    "gui_init_control_slots",
    "AnimStatic::construct",
    "gui_load_progress_widget",
};

} // namespace

void check_anim_controls() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_anim_controls();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_expected / sizeof k_expected[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_expected[i]);
    }
}
