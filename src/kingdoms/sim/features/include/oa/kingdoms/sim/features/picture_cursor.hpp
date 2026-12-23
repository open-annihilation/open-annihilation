// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/combat.h"
#include "oa/sim/sprite_animation.hpp"

namespace oa::kingdoms::sim::features::picture {
namespace clock = oa::sim::sprite_animation;

/// Borrows the resolved sequence only while the packed link is live.
inline clock::Cursor
load(const KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence) noexcept {
    return {cursor.frame, cursor.remaining, cursor.repeat, cursor.sequence ? sequence : nullptr};
}

/// Writes the clock and its link without touching the bytes after repeat.
inline void
store(KingdomsFeatureCursor& cursor, const clock::Cursor& playback, oa_ref32 reference) noexcept {
    cursor.frame = playback.frame_index;
    cursor.remaining = playback.remaining_ticks;
    cursor.repeat = playback.repeat_flag;
    cursor.sequence = reference;
}

/// Starts playback at the requested frame.
inline void bind(
    KingdomsFeatureCursor& cursor,
    const formats::gaf::Sequence* sequence,
    oa_ref32 reference,
    int32_t index = 0
) noexcept {
    clock::Cursor playback{};
    clock::initialize(playback, sequence, index);
    store(cursor, playback, reference);
}

/// Advances one tick. The repeat flag belongs to the binding.
inline bool step(KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence) noexcept {
    auto playback = load(cursor, sequence);
    const bool advanced = clock::tick(playback);
    cursor.frame = playback.frame_index;
    cursor.remaining = playback.remaining_ticks;
    if (!playback.active())
        cursor.sequence = 0;
    return advanced;
}

} // namespace oa::kingdoms::sim::features::picture
