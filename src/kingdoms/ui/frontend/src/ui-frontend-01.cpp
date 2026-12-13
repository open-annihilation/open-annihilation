// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message boxes, the main menu, the game list, and the matchmaking wait.
// A call names the routine and ends the program.

#include "oa/kingdoms/ui/frontend.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::ui::frontend {
namespace {

constexpr std::string_view k_message_names[] = {
    "ui_open_message_box",
    "ui_open_ok_cancel",
    "ui_show_matchmaking_wait",
    "ui_show_main_menu",
    "ui_read_player_options",
    "ui_fill_game_summary",
    "ui_describe_game_rules",
    "ui_show_join_error",
    "ui_handle_game_list_clicks",
};

} // namespace

namespace messages {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_message_names;
}

} // namespace messages

void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::ui::frontend
