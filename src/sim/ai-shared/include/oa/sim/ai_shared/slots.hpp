// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>

namespace oa::sim::ai_shared {

/// Pops a path node from the free chain, growing the store only for an empty chain.
///
/// @param[in,out] heap node store whose free_head() is -1 for an empty chain
/// @param pop replaces the free head with the named node's link
/// @param grow takes a fresh slot according to the store's capacity and failure rules
/// @return the previous head or the result of grow
template <class Heap, class Pop, class Grow>
[[nodiscard]] uint32_t allocate_slot(Heap& heap, Pop pop, Grow grow) {
    const auto head = heap.free_head();
    if (head == -1)
        return grow(heap);
    const auto slot = static_cast<uint32_t>(head);
    pop(heap, slot);
    return slot;
}

/// Counts entries up to the caller's chosen end of a squad, zero for no storage.
///
/// @param squad member list
/// @param first start of the list
/// @param limit end of the used entries or end of the reserved space
/// @param shift log base two of the units per entry, zero for typed pointers
/// @return the signed distance in entries, rounding down after a 32-bit subtraction
template <class Squad, class First, class Limit>
[[nodiscard]] int32_t squad_size(const Squad& squad, First first, Limit limit, unsigned shift) {
    const auto begin = first(squad);
    if (!begin)
        return 0;
    return static_cast<int32_t>(limit(squad) - begin) >> shift;
}

/// Asks the player's squad store for the size of a named squad.
///
/// @param host squad membership and world
/// @param ai the player's controller
/// @param squad squad to count
/// @return its member count
template <class Host, class Player, class Squad>
[[nodiscard]] uint32_t squad_size(const Host& host, const Player& ai, Squad squad) noexcept {
    return host.squad_size(host.context, ai.player, squad);
}

} // namespace oa::sim::ai_shared
