// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message boxes, the main menu, the game list, and the matchmaking wait.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::frontend::messages {

/// Names the message and game-list routines that have no body yet.
///
/// ui_open_message_box opens a message box.
/// ui_open_ok_cancel opens an ok and cancel box.
/// ui_show_matchmaking_wait shows the wait line.
/// ui_show_main_menu opens the main menu.
/// ui_read_player_options reads the saved player options.
/// ui_fill_game_summary refreshes the whole game list. The name is known to be wrong.
/// ui_describe_game_rules writes that game's rules.
/// ui_show_join_error joins the selected game; the error box is only the failure. The name is known to be wrong.
/// ui_handle_game_list_clicks handles clicks on the game list.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::frontend::messages
