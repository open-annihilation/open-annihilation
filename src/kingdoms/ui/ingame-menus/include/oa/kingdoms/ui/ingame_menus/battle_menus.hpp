// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menus opened during a battle: the pause banner, the leader board, the
// battle menu, game information, diplomacy, multiplayer control, exit, the
// reject dialogue, and the save and load list.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::ingame_menus {

/// Names the battle-menu routines that have no body yet.
///
/// ui_open_paused_banner shows the paused banner.
/// ui_open_leaderboard opens the leader board.
/// ui_open_f2_menu opens the battle menu for a single-player, skirmish or multiplayer match.
/// ui_bind_pause_menu handles Resume, Options, Game Info, Diplomacy, Save, Load, Control and Exit.
/// ui_open_f2_dialog finds the open battle menu.
/// ui_open_game_information opens the game information sheet, on the briefing or the settings.
/// ui_bind_game_settings fills the settings rows.
/// ui_read_setting_row writes one settings row.
/// ui_open_diplomacy opens the diplomacy screen.
/// ui_open_multiplayer_control opens the multiplayer control screen.
/// ui_open_exit_menu opens the exit menu.
/// ui_open_reject_dialogue opens the reject dialogue.
/// ui_prepare_save_load_list fills the save or load list.
/// ui_format_saved_game_row shows the side, the map and the game time of the selected save.
/// ui_format_between_missions shows the selected save's radar picture.
/// ui_commit_save_name saves, loads, deletes or cancels from the save screen.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::ingame_menus
