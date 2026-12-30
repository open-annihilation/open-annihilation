// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The players whose chat, pings or drawings this player does not want to see
// (console.player-mute), and the .mute and .unmute lines that choose them.
// Nothing here is told to another machine.
#pragma once

#include "oa/core/player.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::player_mutes {

/// What a mute keeps from view.
inline constexpr uint8_t mute_chat = 1;
inline constexpr uint8_t mute_pings = 2;
inline constexpr uint8_t mute_drawings = 4;
inline constexpr uint8_t mute_all = mute_chat | mute_pings | mute_drawings;

/// Each player slot's mutes, as mute_ bits.
using Mutes = std::array<uint8_t, OA_PLAYER_COUNT>;

/// Runs a .mute or .unmute line.
///
/// ".mute" lists the players muted. ".mute NAME" mutes everything of a
/// player, and "chat", "ping" or "pings", or "draw" or "drawings" before the
/// name only that. ".unmute NAME" ends a player's mutes, and ".unmute" or
/// ".unmute all" everyone's. A name is matched whole first, then as the start
/// of one player's name, without regard to case.
///
/// @param line the line typed
/// @param names each player slot's name; empty for a slot not in the game
/// @param[in,out] mutes the mutes
/// @return the lines to show the player; nothing when the line is no mute command
[[nodiscard]] std::optional<std::vector<std::string>> run_mute_line(
    std::string_view line, std::span<const std::string, OA_PLAYER_COUNT> names, Mutes& mutes
);

} // namespace oa::app::player_mutes
