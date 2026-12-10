// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What SINGLE.GUI offers once the panel has loaded, and where its Any
// Mission button shows.
#pragma once

#include "oa/ui/frontend/options.hpp"

#include <cstdint>

namespace oa::ui::frontend {

/// Which entries SINGLE.GUI can open.
///
/// Each flag starts on. A setup turns an entry off and never turns one back on.
struct SinglePlayerOffers {
    bool saved_games = true; ///< LOADGAME.GUI is in the game data
    bool any_mission = true; ///< the any-mission screen is in the game data
    bool skirmish = true;    ///< the base game can play a skirmish
    bool campaigns = true;   ///< a side of the base game or mod has a campaign
};

/// SINGLE.GUI's record for Any Mission, whose picture is the bone.
inline constexpr const char* kAnyMissionControl = "AnyMsn";

/// The least gap, in pixels, Any Mission keeps from every other shown record
/// when it has to move. Its picture is a pixel or two larger than its record
/// (48 by 44 over the full game's 47 by 42), which the gap covers.
inline constexpr int32_t kAnyMissionGap = 4;

/// Greys or hides the SINGLE.GUI entries the game cannot open, and keeps
/// Any Mission off the other entries.
///
/// Load Game is greyed when saved games are not offered. Any Mission is
/// hidden when it is not offered. Skirmish is greyed when it is not offered,
/// which is the Total Annihilation demo (1997) as the base game: the button
/// stays on the menu, takes no press and its key does nothing. With no
/// campaign, New Campaign is greyed the same way and Any Mission is hidden.
/// Options and Previous Menu are left as the menu authored them. Any Mission
/// is then placed as keep_any_mission_clear places it.
///
/// @param[in,out] panel The loaded SINGLE.GUI.
/// @param offers What this game can open.
void apply_single_player_offers(Panel& panel, SinglePlayerOffers offers) noexcept;

/// Keeps Any Mission off every other shown record of SINGLE.GUI.
///
/// Open Annihilation shows Any Mission from the start (Show Play Any Game),
/// where 3.1c showed it only once DRDEATH was typed, so a layout that leaves
/// the record hidden under its other buttons would have the bone drawn over
/// one of them. Any Mission keeps the place the layout gives it when that
/// place lies on the panel and at least kAnyMissionGap from every other
/// shown record: the full game's, between Load Game and Previous Menu, does.
/// Otherwise it moves to the nearest such place, by straight-line distance
/// from its own; the topmost, then the leftmost, of places as near. With no
/// such place it is hidden.
/// It keeps its size. A hidden record, one with no area and the panel's
/// root count for nothing. The places are the panel's 640 by 480 pixels,
/// which the window scales whole, so they hold at every window size.
///
/// @param[in,out] panel The loaded SINGLE.GUI.
/// @return true when Any Mission keeps its place or moved; false when the
///     panel has no Any Mission with an area, or no place for it
bool keep_any_mission_clear(Panel& panel) noexcept;

} // namespace oa::ui::frontend
