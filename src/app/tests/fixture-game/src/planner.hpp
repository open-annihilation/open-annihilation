// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The planner: what stands on the fixture's map, written as the shared
// record of a frame's draws.
#pragma once

#include "profile.hpp"

#include "oa/present/scene/frame.hpp"

#include <array>
#include <cstdint>

namespace oa::fixture_game {

/// One tower of the match.
struct Tower {
    int32_t x{}; ///< its map column
    int32_t z{}; ///< its map row
    uint8_t team{};
};

/// The towers. The first is the one selected.
inline constexpr std::array<Tower, 3> towers{{{304, 208, 0}, {432, 272, 1}, {656, 336, 1}}};

/// The part of the map a frame shows.
struct Shown {
    int32_t left{};   ///< the map column at its left edge
    int32_t top{};    ///< the map row at its top edge
    int32_t width{};  ///< the picture's pixels across
    int32_t height{}; ///< and down
    float zoom{1};    ///< picture pixels to a map pixel
};

/// Writes a frame's draws: the towers, the selection box of the first of
/// them, and one particle over it. The ground is the profile's terrain.
///
/// @param profile the game's rules and model
/// @param shown the part of the map
/// @param[out] frame the draws, in place of what it held
void fixture_plan_frame(
    const Profile& profile, const Shown& shown, oa::present::scene::Frame& frame
);

} // namespace oa::fixture_game
