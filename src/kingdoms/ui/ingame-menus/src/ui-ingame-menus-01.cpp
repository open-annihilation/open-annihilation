// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menus opened during a battle. A call names the routine and ends the
// program. Nothing here answers as if the routine had run.

#include "oa/kingdoms/ui/ingame_menus.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::ui::ingame_menus {

namespace {

constexpr std::string_view k_not_implemented[] = {
    "ui_open_paused_banner",
    "ui_open_leaderboard",
    "ui_open_f2_menu",
    "ui_bind_pause_menu",
    "ui_open_f2_dialog",
    "ui_open_game_information",
    "ui_bind_game_settings",
    "ui_read_setting_row",
    "ui_open_diplomacy",
    "ui_open_multiplayer_control",
    "ui_open_exit_menu",
    "ui_open_reject_dialogue",
    "ui_prepare_save_load_list",
    "ui_format_saved_game_row",
    "ui_format_between_missions",
    "ui_commit_save_name",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_not_implemented;
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::ui::ingame_menus
