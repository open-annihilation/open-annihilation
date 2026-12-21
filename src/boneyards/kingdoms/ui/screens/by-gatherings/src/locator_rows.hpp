// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lines the locator window shows for an answer.
#pragma once

#include "oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp"
#include "oa/boneyards/screens/locator.hpp"

#include <vector>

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

/// Adds the line for the battle a found person is in: its name alone, or that
/// it was not found.
///
/// @param[in,out] locator the search, whose query is the battle's name
/// @param report the answer; one with no game id says that nothing was found
void add_found_battle_row(screens::Locator* locator, const GameLocateReport* report);

/// Returns the menu of a found person's name.
///
/// @param report the answer
/// @return the lines from the first down; none for a person who is not logged on
[[nodiscard]] std::vector<QuickLine> person_lines(const LocateReport& report);

/// Returns the menu of a found battle's name.
///
/// @param report the answer
/// @return the lines from the first down; none when nothing was found
[[nodiscard]] std::vector<QuickLine> battle_lines(const GameLocateReport& report);

} // namespace oa::boneyards::kingdoms_ui_screens_by_gatherings
