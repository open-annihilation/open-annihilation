// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match's shots, as the shared shot pool reads them.
#pragma once

#include "oa/kingdoms/sim/combat/shots.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::sim::combat {

/// The records and their places. What a shot's end reaches outside the pool is
/// added by the unit that ends it.
struct ShotRecords {
    using Shot = KingdomsShot;

    ShotPool* pool{};

    /// The most shots the pool holds.
    [[nodiscard]] int32_t capacity() const noexcept { return ShotPool::capacity; }

    /// The shots in use, retired ones included.
    [[nodiscard]] int32_t count() const noexcept { return pool->count; }

    /// Sets how many shots are in use.
    void set_count(int32_t count) const noexcept { pool->count = count; }

    /// The shot at a place.
    [[nodiscard]] Shot& at(int32_t place) const noexcept {
        return pool->shots[static_cast<std::size_t>(place)];
    }

    /// Resets the target, the retired bit, the effect, the objects and the model.
    void clear(Shot& shot) const noexcept {
        shot.target = 0;
        shot.flags &= ~OA_KINGDOMS_SHOT_DEAD;
        shot.effect = 0;
        shot.object_a = 0;
        shot.object_b = 0;
        shot.object_c = 0;
        shot.model = 0;
    }

    /// Marks a shot retired.
    void mark(Shot& shot) const noexcept { shot.flags |= OA_KINGDOMS_SHOT_DEAD; }

    /// Whether a shot is retired.
    [[nodiscard]] bool retired(const Shot& shot) const noexcept {
        return (shot.flags & OA_KINGDOMS_SHOT_DEAD) != 0;
    }

    /// Stores the place a shot has before a compaction.
    void remember(Shot& shot, int32_t place) const noexcept {
        shot.link_index = static_cast<uint16_t>(place);
    }

    /// The place a shot had before the last compaction.
    [[nodiscard]] int32_t remembered(const Shot& shot) const noexcept { return shot.link_index; }

    /// The other shot that a shot refers to, or zero.
    [[nodiscard]] oa_ref32 link(const Shot& shot) const noexcept { return shot.slide_link; }

    /// Sets the other shot that a shot refers to.
    void set_link(Shot& shot, oa_ref32 reference) const noexcept { shot.slide_link = reference; }
};

} // namespace oa::kingdoms::sim::combat
