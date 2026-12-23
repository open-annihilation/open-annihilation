// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Current live unit totals by owner, read from the canonical unit table.
#pragma once

#include "oa/core/world.h"

#include <array>
#include <cstdint>

namespace oa::app::battle_counts {

using Counts = std::array<uint32_t, OA_PLAYER_COUNT>;

/// Counts typed, positive-health live units by their current owner.
///
/// Death-pending units and the reserved slot are excluded. Unfinished units
/// count once they have positive health; completion is not required. Each
/// call reads the current records, including births and ownership changes.
///
/// @param world the canonical unit table
/// @return the current counts; all zero when no unit table is bound
[[nodiscard]] inline Counts count_live_units(const oa::World& world) noexcept {
    Counts counts{};
    if (world.units == nullptr)
        return counts;
    for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
        const auto& unit = world.units[slot];
        if (unit.type_index != 0 && oa::unit_is_live_target(unit.flags) && unit.health > 0 &&
            unit.owner_index < counts.size())
            ++counts[unit.owner_index];
    }
    return counts;
}

/// Counts the live units a player may be told of, as count_live_units
/// counts them: every one, or, where the count is held to what the player
/// may know, the player's own and those of others the player is shown.
///
/// @param world the canonical unit table
/// @param held the count holds to what the player may know, as in a game
///     played with other machines without Developer Mode
/// @param viewer the player whose own units always count
/// @param shown tells whether the player is shown a unit: called with the
///     unit's slot, for the others' units alone, and only while held
/// @return the units counted; 0 when no unit table is bound
template <typename Shown>
[[nodiscard]] uint32_t
count_known_units(const oa::World& world, bool held, uint8_t viewer, Shown&& shown) {
    uint32_t count = 0;
    if (world.units == nullptr)
        return count;
    for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
        const auto& unit = world.units[slot];
        if (unit.type_index == 0 || !oa::unit_is_live_target(unit.flags) || unit.health <= 0)
            continue;
        if (held && unit.owner_index != viewer && !shown(slot))
            continue;
        ++count;
    }
    return count;
}

} // namespace oa::app::battle_counts
