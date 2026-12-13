// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The footprint a flying unit leaves on the map.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

namespace oa::kingdoms::sim::movement {

/// Stamps one flying unit's footprint onto the map plots.
///
/// A call ends the program.
///
/// @param[in,out] unit flying unit whose footprint is stamped
/// @param[in,out] game match whose plots receive the footprint
void sim_step_flyers_second(KingdomsUnit& unit, KingdomsGame& game);

/// Clears or restores the footprint a flying unit last wrote.
///
/// A call ends the program.
///
/// @param[in,out] unit flying unit whose saved footprint is visited
/// @param[in,out] game match whose plots hold that footprint
/// @param clear true to clear the footprint, false to restore it
void sim_step_flyers_first(KingdomsUnit& unit, KingdomsGame& game, bool clear);

} // namespace oa::kingdoms::sim::movement
