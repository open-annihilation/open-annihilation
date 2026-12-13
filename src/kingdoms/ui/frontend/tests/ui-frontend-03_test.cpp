// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named screen routines have no body yet.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

using std::string_view;

constexpr string_view k_screens[] = {
    "ui_submit_help_line",
    "ui_commit_help_text",
    "ui_open_confirm_box",
    "ui_fill_key_binding_row",
    "ui_handle_leave_match_clicks",
    "ui_confirm_surrender",
    "ui_return_to_main_menu",
    "ui_bind_interface_options",
    "ui_set_ingame_chat_off",
    "ui_open_sound_options",
};

} // namespace

void check_screens() {
    const auto names = oa::kingdoms::ui::frontend::screens::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_screens / sizeof k_screens[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_screens / sizeof k_screens[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_screens[i]);
    }
}
