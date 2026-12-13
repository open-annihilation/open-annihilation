// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Screen files, help text, key bindings, leaving a battle, and the interface
// and sound options.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend::screens {

/// Names the screen routines that have no body yet.
///
/// ui_submit_help_line loads a panel and stores its help strings. The name is known to be wrong.
/// ui_commit_help_text loads a dialog and stores its help strings. The name is known to be wrong.
/// ui_open_confirm_box opens a confirm box.
/// ui_fill_key_binding_row fills one key-binding row.
/// ui_handle_leave_match_clicks handles the leave-match choices.
/// ui_confirm_surrender opens the surrender confirmation.
/// ui_return_to_main_menu returns to the main menu.
/// ui_bind_interface_options binds the interface option controls.
/// ui_set_ingame_chat_off writes the interface sliders and checkboxes. The name is known to be wrong.
/// ui_open_sound_options opens the sound options.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::frontend::screens
