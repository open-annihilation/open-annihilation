// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The host form's command-line names, team choice and game password encoding.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::multiplayer {

/// Bytes a host-form field can hold, including the trailing zero.
inline constexpr std::size_t host_text_capacity = 16;
/// Characters kept in a host-form field. One longer is refused.
inline constexpr std::size_t host_text_limit = 15;
/// Characters of a player's name the command line gives, as many as a room takes. The
/// form's own field, and the name it saves, keep host_text_limit.
inline constexpr std::size_t host_player_limit = 16;
/// Team mark representing no alliance in the battle room.
inline constexpr uint8_t no_team = 4;
/// First stage-button state index of `PlayerTeam`; state equals this plus team mark.
inline constexpr int32_t team_stage_base = 2;

/// Names the command line gave the host form. An unset field keeps saved text.
struct HostCommand {
    bool player_set{};
    bool game_set{};
    bool password_set{};
    char player[host_player_limit + 1]{};
    char game[host_text_capacity]{};
    char password[host_text_capacity]{};
};

/// Stores each non-empty name. A player's name longer than host_player_limit,
/// or another text longer than host_text_limit, is refused and leaves
/// `command` unchanged. The refusal names the option and does not repeat the
/// password.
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

/// Advances a battle-room team choice to the next team in `0..no_team`.
///
/// Cycles `0 -> 1 -> 2 -> 3 -> 4 -> 0`; any value above `no_team` wraps to `0`.
///
/// @param current the seat's current team mark
/// @return the next team mark in `0..no_team`
[[nodiscard]] uint8_t next_team(uint8_t current) noexcept;

/// Tells the player what `.record` did.
/// @param name the name that was given, empty for the date, time and map
/// @return a sentence for the room's help line
[[nodiscard]] std::string recording_notice(std::string_view name);

/// Computes the 32-bit password code whose low 16 bits identify a game password.
///
/// Hashes `text` with `oa::formats::tdf::buffer_hash` and folds bit 17 and above
/// down onto the low bits (`(sum >> 17) ^ sum`). A null pointer returns zero.
///
/// @param text NUL-terminated password text, or null
/// @return folded hash word
[[nodiscard]] uint32_t password_code(const char* text) noexcept;

/// Writes or clears the game password fields of a host's player information.
///
/// Keeps at most `host_text_limit` characters. An empty password clears the
/// password word and the `OA_KINGDOMS_INFO_HI_PASSWORD` bit of `info.flags_hi`. A
/// non-empty password sets that bit and writes the low 16 bits of `password_code`
/// in little-endian order into `info.block_after_stored_text`.
///
/// @param[in,out] info the host's player information block
/// @param password game password text, empty for an unlocked game
void apply_game_password(KingdomsPlayerInfo& info, std::string_view password) noexcept;

} // namespace oa::kingdoms::ui::multiplayer
