// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pool of shots in flight: claiming, walking, retiring and compacting.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::sim::projectiles_shared {

// `Pool` reads and writes the game's own pool. A reference to a shot is its
// place plus one, and zero is none. Each routine names the members it calls:
// - `Shot`: the record.
// - `count()`, `set_count(count)`, `capacity()`: records in use, and the most
//   there can be.
// - `at(place)`: the record at a place.
// - `clear(shot)`: resets what a claimed record must not keep.
// - `followed(shot)`, `hold(shot)`: whether the camera follows the shot, and
//   leaving the camera where the shot is.
// - `release(shot)`: ends what the shot carries.
// - `mark(shot)`, `retired(shot)`: sets and reads the retired bit.
// - `retire(shot)`: the game's whole retirement.
// - `compact()`: the game's whole compaction.
// - `remember(shot, place)`, `remembered(shot)`: the place a shot had before
//   the last compaction.
// - `link(shot)`, `set_link(shot, reference)`: the other shot it refers to.
// - `follow(from, to)`: tells the camera that a shot moves to another place.

/// Which records a walk visits.
enum class Walk {
    started, ///< As many as were in use when it began.
    live,    ///< Every one in use, with those claimed or lost on the way.
};

/// When cancelling shots compacts the pool.
enum class Compaction {
    each,   ///< After every cancelled shot, while the walk goes on.
    if_any, ///< Once at the end, when a shot was cancelled.
    at_end, ///< Once at the end, always.
};

/// Takes the first record past those in use.
/// @param pool the game's pool
/// @return the record, or null when the pool is full
template <class Pool>
[[nodiscard]] typename Pool::Shot* claim(Pool& pool) {
    const int32_t count = pool.count();
    if (count < 0 || count >= pool.capacity())
        return nullptr;
    typename Pool::Shot& shot = pool.at(count);
    pool.set_count(count + 1);
    pool.clear(shot);
    return &shot;
}

/// Steps the records of a pool by place.
///
/// @param pool the game's pool
/// @param rule which records to visit
/// @param step called with each record
/// @quirk A compaction inside a step moves later records down while the walk
///        goes on to the next place. The record that took the current place is
///        passed over, and Walk::started then steps old records past the end.
template <class Pool, class Step>
void walk_shots(Pool& pool, Walk rule, Step step) {
    const int32_t started = pool.count();
    for (int32_t place = 0;
         place < (rule == Walk::live ? pool.count() : started) && place < pool.capacity();
         ++place)
        step(pool.at(place));
}

/// Retires a shot. It keeps its place until the next compaction.
///
/// A camera that follows it stays where it ended.
/// @param pool the game's pool
/// @param shot the record
template <class Pool>
void retire(Pool& pool, typename Pool::Shot& shot) {
    if (pool.followed(shot))
        pool.hold(shot);
    pool.release(shot);
    pool.mark(shot);
}

/// Moves the live records down over the retired ones, in order.
///
/// @param pool the game's pool
/// @param places room for the new place of every record in use. With it every
///        link follows its shot, and a link to a retired shot is cleared.
/// @quirk Without `places` only the shots that move have their links repaired.
///        A shot that keeps its place keeps its link, even when the other shot
///        moved, and a link to a retired shot stays as it was.
template <class Pool>
void compact(Pool& pool, std::span<int16_t> places = {}) {
    const int32_t count = pool.count();
    if (count <= 0)
        return;
    const bool every_link = places.size() >= static_cast<std::size_t>(count);
    int32_t live = 0;
    for (int32_t place = 0; place < count; ++place) {
        auto& shot = pool.at(place);
        pool.remember(shot, place);
        const bool retired = pool.retired(shot);
        if (every_link)
            places[static_cast<std::size_t>(place)] =
                retired ? int16_t{-1} : static_cast<int16_t>(live);
        if (retired)
            continue;
        if (place != live) {
            pool.follow(place, live);
            pool.at(live) = shot;
        }
        ++live;
    }
    pool.set_count(live);
    for (int32_t place = 0; place < live; ++place) {
        auto& shot = pool.at(place);
        const uint32_t link = pool.link(shot);
        if (link == 0)
            continue;
        const uint32_t other = link - 1U;
        if (every_link) {
            const bool kept = other < static_cast<uint32_t>(count) && places[other] >= 0;
            pool.set_link(shot, kept ? static_cast<uint32_t>(places[other]) + 1U : 0U);
            continue;
        }
        if (pool.remembered(shot) == place)
            continue;
        for (int32_t candidate = 0; candidate < live; ++candidate) {
            if (static_cast<uint32_t>(pool.remembered(pool.at(candidate))) != other)
                continue;
            pool.set_link(shot, static_cast<uint32_t>(candidate) + 1U);
            break;
        }
    }
}

/// Retires the shots a unit loses, and compacts them away.
///
/// @param pool the game's pool
/// @param rule when to compact
/// @param lost tells whether a shot goes
/// @quirk With Compaction::each the shot that moves into a cancelled one's
///        place is not asked about, so the second of two neighbours stays.
template <class Pool, class Lost>
void cancel_shots(Pool& pool, Compaction rule, Lost lost) {
    bool any = false;
    walk_shots(pool, Walk::live, [&](typename Pool::Shot& shot) {
        if (!lost(shot))
            return;
        pool.retire(shot);
        any = true;
        if (rule == Compaction::each)
            pool.compact();
    });
    if (rule == Compaction::at_end || (rule == Compaction::if_any && any))
        pool.compact();
}

} // namespace oa::sim::projectiles_shared
