// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Screen files, help text, key bindings, leaving a battle, and the interface
// and sound options.

#include "oa/kingdoms/ui/frontend/screens.hpp"

namespace oa::kingdoms::ui::frontend::screens {
namespace {

constexpr std::string_view k_screen_names[] = {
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

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_screen_names;
}

} // namespace oa::kingdoms::ui::frontend::screens
