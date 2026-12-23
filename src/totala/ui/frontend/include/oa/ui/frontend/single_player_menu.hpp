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

/// How far a button's frame, painted in the menu's background round the
/// button, reaches past its record, in pixels: the full game's SINGLEBG
/// paints each Single Player button in a riveted frame from 8 pixels above
/// its record to 9 below and from 10 left of it to 9 right of it, with a
/// knob that reaches 26 right of it; a 120 by 20 record, as a button laid
/// out over its picture has, is reached 7 below and 24 right. Mods that
/// move the buttons paint the same frame round them.
struct ButtonFrameReach {
    int32_t left{};   ///< pixels left of the record's left edge
    int32_t top{};    ///< pixels above the record's top edge
    int32_t right{};  ///< pixels right of the record's right edge
    int32_t bottom{}; ///< pixels under the record's bottom edge
};

/// The reach keep_any_mission_clear keeps Any Mission off.
inline constexpr ButtonFrameReach kButtonFrameReach{10, 8, 26, 9};

/// The least gap, in pixels, Any Mission keeps from every other shown
/// button's frame when it has to move.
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

/// Keeps Any Mission off every other shown record of SINGLE.GUI and the
/// frame painted round it.
///
/// Open Annihilation shows Any Mission from the start (Show Play Any Game),
/// where 3.1c showed it only once DRDEATH was typed, so a layout that leaves
/// the record hidden under its other buttons would have the bone drawn over
/// one of them. Each other shown record counts with its frame: the record
/// widened by kButtonFrameReach. Any Mission keeps the place the layout gives
/// it when that place lies on the panel and meets no frame: the full game's,
/// between Load Game and Previous Menu, does. Otherwise it moves to the
/// nearest place, by straight-line distance from its own, that lies on the
/// panel and at least kAnyMissionGap from every frame; the topmost, then the
/// leftmost, of places as near. When it moved straight up or down, and a
/// frame lies above and below it in its columns, it is then centred between
/// those two frames; when it moved straight across between two frames in its
/// rows, it is centred between them. With no place it is hidden. It keeps
/// its size. A hidden record, one with no area and the panel's root count
/// for nothing. The places are the panel's 640 by 480 pixels, which the
/// window scales whole, so they hold at every window size.
///
/// @param[in,out] panel The loaded SINGLE.GUI.
/// @return true when Any Mission keeps its place or moved; false when the
///     panel has no Any Mission with an area, or no place for it
bool keep_any_mission_clear(Panel& panel) noexcept;

} // namespace oa::ui::frontend
