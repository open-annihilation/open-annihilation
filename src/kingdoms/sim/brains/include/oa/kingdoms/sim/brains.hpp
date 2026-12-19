// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A digest of a Kingdoms match. Seating a brain is the shared host's work.
#pragma once

#include <cstdint>

namespace oa::kingdoms::sim::brains {

/// One live unit folded into a match digest. Integers only, so two runs agree.
struct DigestUnit {
    int32_t slot{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t health{};
    uint32_t mana_bits{};
    uint32_t flags{};
};

/// Folds the tick and the live units into one digest.
///
/// The same units and tick produce the same digest. Clocks are not read.
/// A null `units` or a negative `count` is no units.
///
/// @param units live units, or null when there are none
/// @param count how many units `units` holds
/// @param tick the simulation tick
/// @return the digest
[[nodiscard]] uint64_t world_digest(const DigestUnit* units, int count, uint64_t tick);

} // namespace oa::kingdoms::sim::brains
