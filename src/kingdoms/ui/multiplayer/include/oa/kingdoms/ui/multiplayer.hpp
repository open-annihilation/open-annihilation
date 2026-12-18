// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The host form's command-line names.
#pragma once

#include "oa/kingdoms/netgame/lobby/battle_room.hpp"

#include <cstddef>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::multiplayer {

/// Bytes a host-form field can hold, including the trailing zero.
inline constexpr std::size_t host_text_capacity = 16;
/// Characters kept in a host-form field. One longer is refused.
inline constexpr std::size_t host_text_limit = 15;

/// Names the command line gave the host form. An unset field keeps saved text.
struct HostCommand {
    bool player_set{};
    bool game_set{};
    bool password_set{};
    char player[host_text_capacity]{};
    char game[host_text_capacity]{};
    char password[host_text_capacity]{};
};

/// Stores each non-empty name. A name of 16 characters or more is refused
/// and leaves `command` unchanged. The refusal names the option and does
/// not repeat the password.
///
/// @param player `--player-name`, empty when it was not given
/// @param game `--game-name`, empty when it was not given
/// @param password `--game-password`, empty when it was not given
/// @param[out] command the names that fit
/// @return empty when every given name fits, otherwise the refusal
[[nodiscard]] std::string accept_host_texts(
    std::string_view player, std::string_view game, std::string_view password, HostCommand& command
);

/// Copies a saved name into each field the command did not set.
///
/// A saved name longer than 15 characters keeps its first 15. An empty
/// saved name leaves the field unset. A field the command set is kept.
///
/// @param[in,out] command the names already accepted
/// @param player the saved player name
/// @param game the saved battle name
/// @param password the saved password
void keep_saved_host_texts(
    HostCommand& command, std::string_view player, std::string_view game, std::string_view password
);

/// Points the host form at `command` when any name was set.
///
/// With no name set, `launch` is left as it was, including a launch a
/// caller already filled. The three pointers then address the buffers in
/// `command`, and an unset buffer is an empty name.
///
/// @param[in,out] launch the names the host form reads
/// @param command the names, which must outlive `launch`'s pointers
void bind_host_command(netgame::lobby::HostedNames& launch, HostCommand& command) noexcept;

} // namespace oa::kingdoms::ui::multiplayer
