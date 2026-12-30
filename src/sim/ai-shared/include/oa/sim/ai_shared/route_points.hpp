// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace oa::sim::ai_shared::route_points {

/// Local navigation marks shared by both games.
inline constexpr uint8_t stored = 1, pending = 2, changed = 8;

/// Installs a bounded path. An empty result leaves the old pairs in place.
///
/// @param[in,out] nav local navigator
/// @param size number of pairs returned
/// @param capacity maximum pairs held
/// @param put writes a pair by index
/// @param rejected tests whether the goal still excludes the unit
/// @param failed_event order event for an unsuccessful search
/// @param raise signals the goal's order
/// @param release ends the active search
/// @return whether the search failed
template <class Navigator, class Put, class Rejected, class Raise, class Release>
bool store(
    Navigator& nav,
    std::size_t size,
    std::size_t capacity,
    Put put,
    Rejected rejected,
    uint32_t failed_event,
    Raise raise,
    Release release
) {
    const bool failed = size == 0 && rejected();
    if (size == 0) {
        if (failed)
            raise(failed_event);
        nav.flags &= static_cast<uint8_t>(~stored);
    } else {
        const auto count = static_cast<int32_t>(std::min(size, capacity));
        for (int32_t i = 0; i < count; ++i)
            put(i);
        if constexpr (requires { nav.point_count; })
            nav.point_count = count;
        else
            nav.count = static_cast<uint32_t>(count);
        nav.flags |= stored;
    }
    release();
    nav.flags |= changed;
    return failed;
}

/// Slides remaining pairs to the front. Remote paths carry no local marks.
///
/// @param[in,out] nav navigator
/// @param count current number of pairs
/// @param amount number to remove
/// @param move copies a pair from the source to the destination index
/// @param invalid handles a request past the end
template <class Navigator, class Count, class Move, class Invalid>
void drop(Navigator& nav, Count count, Count amount, Move move, Invalid invalid) {
    if (!amount)
        return;
    if (amount > count) {
        invalid();
        return;
    }
    for (Count i = amount; i < count; ++i)
        move(i, i - amount);
    count -= amount;
    if constexpr (requires { nav.point_count; })
        nav.point_count = count;
    else
        nav.count = count;
    if constexpr (requires { nav.flags; }) {
        if (count < 2)
            nav.flags &= static_cast<uint8_t>(~stored);
        nav.flags |= changed;
    }
}

/// Tests the five-unit radius with a signed, wrapping squared distance.
///
/// @param x unit X in 16.16
/// @param z unit Z in 16.16
/// @param next second route pair in whole units
/// @return whether to discard the first point
template <class Pair>
[[nodiscard]] constexpr bool reached(int32_t x, int32_t z, Pair next) noexcept {
    constexpr int32_t radius_squared = 25;
    const auto [px, pz] = next;
    const auto dx = static_cast<uint32_t>((x >> 16) - px);
    const auto dz = static_cast<uint32_t>((z >> 16) - pz);
    return static_cast<int32_t>(dx * dx + dz * dz) <= radius_squared;
}

/// Expands whole pairs into flat 16.16 points, repeating the last pair.
///
/// @param count available pairs
/// @param request requested points
/// @param read reads a whole pair by index
/// @param write returns the destination triple by index
/// @param empty handles a positive request without a pair
template <class Read, class Write, class Empty>
void expand(int32_t count, int32_t request, Read read, Write write, Empty empty) {
    if (request <= 0)
        return;
    if (count <= 0) {
        empty();
        return;
    }
    constexpr int32_t unit = 65536;
    for (int32_t i = 0; i < request; ++i) {
        const auto [x, z] = read(std::min(i, count - 1));
        auto* point = write(static_cast<std::size_t>(i));
        point[0] = x * unit;
        point[1] = 0;
        point[2] = z * unit;
    }
}

/// Tests the unsigned retry deadline, including when it wraps.
///
/// @param flags navigator marks
/// @param stamp last search tick
/// @param tick current tick
/// @param wait minimum ticks between searches
/// @return whether to claim the search and stamp this tick
[[nodiscard]] constexpr bool
ready(uint8_t flags, uint32_t stamp, uint32_t tick, uint32_t wait) noexcept {
    return (flags & pending) && tick >= stamp + wait;
}

} // namespace oa::sim::ai_shared::route_points
