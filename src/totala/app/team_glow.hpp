// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The light of nanolathe streams and unfinished units in the 3D views, in the
// game's green or in the team's colour (ui.team-coloured-nanolathe).

#pragma once

#include "oa/core/player.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace oa::app {

/// Red, green and blue of a light, its strongest channel 1.
using GlowTint = std::array<float, 3>;

/// Each player's tint, by slot.
using TeamGlow = std::array<GlowTint, OA_PLAYER_COUNT>;

/// Returns a colour's tint. A colour darker than a third keeps its share of
/// that, so that a black team's light stays dim.
///
/// @param colour red, green and blue
/// @return the tint
[[nodiscard]] inline GlowTint glow_tint(const std::array<uint8_t, 3>& colour) noexcept {
    constexpr uint8_t darkest = 85;
    const auto strongest = static_cast<float>(std::max({colour[0], colour[1], colour[2], darkest}));
    return {
        static_cast<float>(colour[0]) / strongest,
        static_cast<float>(colour[1]) / strongest,
        static_cast<float>(colour[2]) / strongest
    };
}

/// Returns a player's tint.
///
/// @param teams each player's tint, or null for the game's green
/// @param slot the player's slot
/// @param green the tint without the hack
/// @return the tint
[[nodiscard]] inline GlowTint
player_glow(const TeamGlow* teams, uint8_t slot, const GlowTint& green) noexcept {
    return teams != nullptr && slot < teams->size() ? (*teams)[slot] : green;
}

} // namespace oa::app
