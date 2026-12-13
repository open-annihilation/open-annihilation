// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The seat advance of a Kingdoms network match, and the finish wait that
// advance runs for the local seat.
#pragma once

#include "oa/kingdoms/core/game.hpp"

#include <stdint.h>

namespace oa::kingdoms::netgame::match_status {

/// Starts the local finish wait for one seat.
///
/// A call prints `not implemented:` and the routine name, then ends the program.
///
/// @param[in,out] game match the wait is stored on
/// @param seat seat the wait was asked for
void net_mark_respawn_wait(KingdomsGame& game, uint8_t seat);

/// Ends the local finish wait for one seat.
///
/// A call prints `not implemented:` and the routine name, then ends the program.
///
/// @param[in,out] game match the wait is stored on
/// @param seat seat the wait was cleared for
void net_clear_respawn_wait(KingdomsGame& game, uint8_t seat);

/// Advances every occupied seat one step of the match.
///
/// A call prints `not implemented:` and the routine name, then ends the program.
///
/// @param[in,out] game match whose seats advance
/// @param iterations steps this frame runs
/// @param steps_left steps still to run after this one
void net_tick_player_status(KingdomsGame& game, int32_t iterations, int32_t steps_left);

} // namespace oa::kingdoms::netgame::match_status
