// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <bit>
#include <cstdint>

namespace oa::sim::effect_particles::steps {

/// Visits one ordered layer. An erase can shift the next item into the current slot.
/// @param more whether another entry remains
/// @param at reads an emitter from the layer
/// @param finished tests expiry before any update
/// @param retire releases an expired entry and returns the next index
/// @param advance ticks a live emitter and keeps it in order
template <class More, class At, class Finished, class Retire, class Advance>
void tick_layer(More more, At at, Finished finished, Retire retire, Advance advance) {
    uint32_t index = 0;
    while (more(index)) {
        auto&& item = at(index);
        if (finished(item))
            index = retire(index, item);
        else {
            advance(index, item);
            ++index;
        }
    }
}

/// Walks a particle chain, saving the successor before an erased node is recycled.
/// @param first first link, equal to end for an empty chain
/// @param end empty link or sentinel
/// @param next reads the successor of a live link
/// @param spent steps one particle and returns whether to remove it
/// @param erase unlinks and releases one node
template <class Link, class Next, class Spent, class Erase>
void walk(Link first, Link end, Next next, Spent spent, Erase erase) {
    auto previous = end;
    while (first != end) {
        const auto following = next(first);
        if (spent(first))
            erase(previous, first, following);
        else
            previous = first;
        first = following;
    }
}

/// Adds a scaled drift with 32-bit wrap.
/// @param value old component
/// @param rate wind or gravity component
/// @param scale per-tick factor
[[nodiscard]] inline int32_t drift(int32_t value, int32_t rate, int32_t scale) {
    return std::bit_cast<int32_t>(
        static_cast<uint32_t>(value) + static_cast<uint32_t>(rate) * static_cast<uint32_t>(scale)
    );
}

/// Advances the smoke position and reloads the delay exactly on expiry.
/// @param[in,out] puff record providing position and frame
/// @param remaining old delay, returned by value for packed fields
/// @param hold base frame period
/// @param wind_x horizontal wind
/// @param gravity vertical drift
/// @param wind_z depth wind
/// @param rise gravity multiplier for this class
/// @param scaled draws a delay below the given half-period
/// @param wind_multiplier horizontal drift factor for the particle class
/// @return updated frame delay
template <class Puff, class Scaled>
[[nodiscard]] int32_t drift_puff(
    Puff& puff,
    int32_t remaining,
    int32_t hold,
    int32_t wind_x,
    int32_t gravity,
    int32_t wind_z,
    int32_t rise,
    Scaled scaled,
    int32_t wind_multiplier = 8
) {
    puff.position.x = drift(puff.position.x, wind_x, wind_multiplier);
    puff.position.y = drift(puff.position.y, gravity, rise);
    puff.position.z = drift(puff.position.z, wind_z, wind_multiplier);
    remaining = std::bit_cast<int32_t>(static_cast<uint32_t>(remaining) - 1u);
    if (!remaining) {
        puff.frame = std::bit_cast<int32_t>(static_cast<uint32_t>(puff.frame) + 1u);
        const auto half = hold / 2;
        remaining = drift(half, scaled(half), 1);
    }
    return remaining;
}
} // namespace oa::sim::effect_particles::steps
