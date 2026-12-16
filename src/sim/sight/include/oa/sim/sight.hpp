// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::sim::sight {

/// Tests the two upper near corners and then the two lower far corners.
/// Coordinates and extents are wrapping 16.16 words.
///
/// @param point upper near corner at the smaller x
/// @param width extent along x
/// @param height distance down to the far edge
/// @param depth extent along z
/// @param seen tests one corner in the viewer's sight grid
/// @return whether any corner is visible
template <class Seen>
bool corners_visible(
    std::array<uint32_t, 3> point, uint32_t width, uint32_t height, uint32_t depth, Seen seen
) {
    if (seen(point))
        return true;
    point[0] += width;
    if (seen(point))
        return true;
    point[2] += depth;
    point[1] -= height;
    if (seen(point))
        return true;
    point[0] -= width;
    return seen(point);
}

/// Refills the mapped bits and each player's coverage before rebuilding unit sight.
///
/// @param[out] mapped mapped bytes to fill, empty to keep the explored ground
/// @param mapping whether ground starts unexplored
/// @param line_of_sight whether cells start unseen
/// @param players player slots in match order
/// @param coverage returns the player's span of counts, empty for an inactive slot
/// @param[in,out] units unit table including the reserved first slot
/// @param live selects the units that contribute sight
/// @param stamp rebuilds one unit's sight using the game's player references
template <class Player, class Coverage, class Unit, class Live, class Stamp>
void refill(
    std::span<std::byte> mapped,
    bool mapping,
    bool line_of_sight,
    std::span<Player> players,
    Coverage coverage,
    std::span<Unit> units,
    Live live,
    Stamp stamp
) {
    std::fill(mapped.begin(), mapped.end(), mapping ? std::byte{} : std::byte{0xff});
    for (std::size_t index = 0; index < players.size(); ++index) {
        auto cells = coverage(index, players[index]);
        using Count = typename decltype(cells)::value_type;
        std::fill(cells.begin(), cells.end(), line_of_sight ? Count{} : Count{1});
    }
    for (std::size_t index = 1; index < units.size(); ++index)
        if (live(units[index]))
            stamp(index, units[index]);
}

/// Computes the last tick on which a remembered sight is kept.
/// @param tick simulation tick at the time of the sight
/// @param duration ticks to add
/// @return the sum wrapping at 32 bits
[[nodiscard]] constexpr uint32_t deadline(uint32_t tick, int32_t duration) noexcept {
    return tick + static_cast<uint32_t>(duration);
}

/// Tests a sight deadline using unsigned ticks.
/// @param expiry last tick on which the sight is kept
/// @param tick current simulation tick
/// @return true after the deadline
[[nodiscard]] constexpr bool expired(uint32_t expiry, uint32_t tick) noexcept {
    return expiry < tick;
}

/// Closes gaps in queue order, leaving the unused tail intact.
/// @param[in,out] entries occupied part of the queue
/// @param tick current simulation tick
/// @param expiry reads a record's deadline by value
/// @return number of records kept
template <class Record, class Expiry>
int32_t compact(std::span<Record> entries, uint32_t tick, Expiry expiry) {
    auto out = entries.begin();
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        if (expired(expiry(*it), tick))
            continue;
        if (out != it)
            *out = *it;
        ++out;
    }
    return static_cast<int32_t>(out - entries.begin());
}

/// Removes expired stamps before moving any record. A stamp can change the
/// queue's end. The conditional pass tracks the initial count less removals,
/// while an unconditional pass takes its count from the compacted range.
///
/// @param[in,out] entries bounded store, including unused slots
/// @param[in,out] count occupied records
/// @param tick current simulation tick
/// @param always_compact close gaps even without a removal
/// @param expiry reads a record's deadline by value
/// @param remove takes one record's stamp out of coverage
template <class Record, std::size_t Capacity, class Expiry, class Remove>
void expire(
    Record (&entries)[Capacity],
    int32_t& count,
    uint32_t tick,
    bool always_compact,
    Expiry expiry,
    Remove remove
) {
    constexpr auto capacity = static_cast<int32_t>(Capacity);
    const auto end = [&] { return std::clamp(count, 0, capacity); };
    auto remaining = end();
    for (int32_t index = 0; index < end(); ++index) {
        if (expired(expiry(entries[index]), tick)) {
            remove(entries[index]);
            --remaining;
        }
    }
    if (always_compact || remaining != end()) {
        const auto size = static_cast<std::size_t>(end());
        const auto kept = compact(std::span{entries, size}, tick, expiry);
        count = always_compact ? kept : remaining;
    }
}

} // namespace oa::sim::sight
