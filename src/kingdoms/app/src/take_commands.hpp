// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>
#include <string_view>

#include "oa/kingdoms/core/game.h"

namespace oa::kingdoms::app {

namespace match_calls {
struct Setup;
} // namespace match_calls

/// How long nothing may have arrived from a player whose units may be taken.
inline constexpr uint32_t take_silence_ms = 30'000;

/// Who gave this machine's player the right to take their units, and the take that waits.
/// A saved game does not keep it.
struct TakeOrders {
    /// By seat, whether .give named this machine's player and .stopgive has not since.
    bool granted[OA_KINGDOMS_PLAYER_COUNT]{};
    /// By seat, whether the player asked for the units of the silent one.
    bool claimed[OA_KINGDOMS_PLAYER_COUNT]{};
    uint8_t silent{};    ///< the seat whose units are asked for
    uint32_t due{};      ///< the tick at which they go over, while `waiting`
    bool waiting{};      ///< a take waits for `due`
    bool with_monarch{}; ///< this machine's player asked for the monarch too
};

/// Reads a line the local player is about to say in a battle: .give, .stopgive, .take or
/// .takecmd of sharing.recorder-take-give.
///
/// @param[in,out] state the match; the line is only talk without the hack
/// @param text the line as typed
/// @return whether the line goes on to the other players
[[nodiscard]] bool say_take_command(match_calls::Setup& state, std::string_view text);

/// Reads a line another player said in a battle.
///
/// @param[in,out] state the match; the line is only talk without the hack
/// @param sender the seat of the player who said it
/// @param line the line, with the player's name before it
void hear_take_command(match_calls::Setup& state, uint8_t sender, std::string_view line);

/// Hands over the units of the silent player once the wait is over. Runs once a tick.
///
/// @param[in,out] state the match
void step_take_command(match_calls::Setup& state);

} // namespace oa::kingdoms::app
