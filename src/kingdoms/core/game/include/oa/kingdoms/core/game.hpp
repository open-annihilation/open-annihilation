// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms match records. The layouts are in game.h, which compiles as C11
// and as C++20. In C++ the types live in namespace oa::kingdoms.
#pragma once

#include "oa/kingdoms/core/game.h"

namespace oa::kingdoms {

/// Tells whether a seat counts another as an ally: it has allied that seat,
/// and its second alliance row (`block_after_allied`) marks the alliance
/// returned.
///
/// Every machine keeps the second row for its seats: it is marked when the
/// other seat allies this one back, at once for a computer seat, and for a
/// mission's friendly seat when the mission starts. A seat allied one way
/// stays an enemy, for orders, targets and return fire alike. A seat always
/// counts itself as it does in its first row.
///
/// @param seat the seat whose alliance rows are read
/// @param other seat index, below OA_KINGDOMS_PLAYER_RECORD_COUNT
/// @return true when both rows mark `other`; false past the eleven records
[[nodiscard]] inline bool seat_counts_ally(const KingdomsPlayer& seat, uint32_t other) noexcept {
    if (other >= OA_KINGDOMS_PLAYER_RECORD_COUNT || seat.allied[other] == 0)
        return false;
    return other == seat.index || seat.block_after_allied[other] != 0;
}

} // namespace oa::kingdoms
