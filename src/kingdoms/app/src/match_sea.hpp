// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sea the live picture samples, fed from the ground Kingdoms draws, and
// the rings its shots leave.
#pragma once

#include "oa/app/shell/live_picture.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/present/scene/terrain_source.hpp"

#include <cstdint>
#include <vector>

namespace oa::kingdoms::app {

/// Lays the ground Kingdoms draws onto the parsed map the sea samples.
///
/// A map that already names its tiles is left as it stands. A Kingdoms map
/// has none: its heights become the map's cells, and each square of the
/// ground becomes a tile. Nothing of the tiles is published until the whole
/// ground is read, so a picture that is not ready yet is tried again.
///
/// @param[in,out] map the parsed map
/// @param ground the ground the picture draws
/// @return true once the map holds heights and tiles the sampler can read
bool lay_sea_ground(formats::tnt::Map& map, const oa::present::scene::TerrainSource& ground);

/// Drops rings the picture no longer draws.
///
/// @param[in,out] stirs the rings kept for the match
/// @param now the simulation's tick
void freshen_sea_stirs(std::vector<oa::app::LiveStir>& stirs, uint32_t now);

/// Records one ring where a shot meets the sea, in map pixels.
///
/// A lava sea and a sea that swallows shots record none. A gun or a hit
/// records only between the sea and a deck's height above it; a shot in the
/// water records only at the surface. `x`, `y` and `z` are 16.16 map pixels.
///
/// @param[in,out] stirs the rings kept for the match
/// @param map the parsed map, or null before it loads
/// @param now the simulation's tick
/// @param lava a lava sea shows no rings
/// @param swallows a sea that swallows shots shows no rings
/// @param x across the map
/// @param y the height
/// @param z down the map
/// @param kind 0 for a gun, 1 for a hit and 2 for a shot in the water
void note_sea_shot(
    std::vector<oa::app::LiveStir>& stirs,
    const formats::tnt::Map* map,
    uint32_t now,
    bool lava,
    bool swallows,
    int32_t x,
    int32_t y,
    int32_t z,
    uint8_t kind
);

} // namespace oa::kingdoms::app
