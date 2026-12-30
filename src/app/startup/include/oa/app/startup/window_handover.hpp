// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window passed on between the setup, the choice of a game and the games,
// with the words it shows while a game starts.
#pragma once

#include "oa/app/startup/game_locate.hpp"

namespace oa::app {

/// Keeps the window that closes next for the choice of a game or a setup,
/// which draw at once: the last picture stays until then.
void keep_window_for_next_screen();

/// Keeps the window that closes next for a game, and shows that the game is
/// starting in the game's own colours until it draws.
///
/// @param game the game that starts next
void keep_window_for_game(GameId game);

} // namespace oa::app
