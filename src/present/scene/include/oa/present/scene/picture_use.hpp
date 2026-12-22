// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The kinds of picture a game may give palettes of their own. A draw names
// its kind, and a game's render profile answers with the colours.
#pragma once

#include <cstdint>

namespace oa::present {

/// Which picture a set of colours is asked for. A game whose pictures share
/// one set gives the same tables for several uses, or for all.
enum class PictureUse : uint8_t {
    terrain, ///< the map's ground and its minimap
    unit,    ///< a model, in the colour set its draw names
    feature, ///< a map sprite
    effect,  ///< an explosion, a particle or a shadow sprite, which share one set
    logo,    ///< a player's emblem
    cursor,  ///< a cursor
    panel,   ///< an interface picture
    font,    ///< a glyph: a panel's colours, one entry of them the text's own
    display, ///< a picture of the game's shared set, belonging to no side, map or panel
};

} // namespace oa::present
