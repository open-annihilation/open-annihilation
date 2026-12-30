// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The start of the fixture: a game of two teams' towers on a made-up map,
// which only a build with tests holds. It proves that a game needs no more
// of the shared code than its seams give.
#pragma once

#include "oa/app/shell/game_starts.hpp"

namespace oa::fixture_game {

/// The unit limits the shared setting keeps to in this game.
inline constexpr oa::data::limits::UnitsPerPlayer fixture_unit_limits{};

/// Runs the fixture until its window closes or its frames are drawn.
///
/// @param facts what the command line tells every game's start
/// @param services what the engine does for every game that runs
/// @return the program's exit status
int fixture_game_start(
    const oa::app::GameStartFacts& facts, oa::ui::game_switch::GameServices& services
);

} // namespace oa::fixture_game
