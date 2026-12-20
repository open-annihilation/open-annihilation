// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lines the locator window shows for an answer.
#pragma once

#include "oa/boneyards/screens/locator.hpp"

namespace oa::boneyards::kingdoms_ui_screens_by_gatherings {

/// Adds the lines for a player search's answer, each in a row's detail.
///
/// The first line names the player, or says that the player was not found.
///
/// @param[in,out] locator the search
/// @param report the answer
void add_player_rows(screens::Locator* locator, const LocateReport* report);

/// Adds the lines for one answer to a battle search, each in a row's detail.
///
/// @param[in,out] locator the search
/// @param report the answer; one with no game id says that nothing was found
void add_battle_rows(screens::Locator* locator, const GameLocateReport* report);

} // namespace oa::boneyards::kingdoms_ui_screens_by_gatherings
