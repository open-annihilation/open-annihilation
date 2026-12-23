// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/features_shared/placement.hpp"

namespace oa::sim::features_shared {

inline constexpr uint32_t smoke_period = 3;
inline constexpr int32_t fixed_unit = 1 << 16;

/// Visits the slots active at the start of the walk. A visit can unlink its
/// record or put another at the head, so read the next link first.
///
/// @param tick simulation tick
/// @param slot active head
/// @param lookup resolves a slot or returns null to end the walk
/// @param visit updates the slot, given its index, record and smoke cadence
template <class Lookup, class Visit>
void tick_active(uint32_t tick, int32_t slot, Lookup lookup, Visit visit) {
    const bool smoke_due = tick % smoke_period == 0;
    while (slot != -1) {
        auto* record = lookup(slot);
        if (!record)
            return;
        const int32_t next = record->next;
        visit(slot, *record, smoke_due);
        slot = next;
    }
}

/// Moves a model in 16.16 units, sampling the floor after the move.
///
/// @param[in,out] position model centre
/// @param[in,out] velocity displacement per tick
/// @param sea_level water height in whole units
/// @param gravity downward acceleration in 16.16 units
/// @param mean_height mean ground height at the new position in whole units
/// @return true when sinking above a zero-height floor
template <class Point, class Height>
bool fall(
    Point& position, Point& velocity, uint8_t sea_level, int32_t gravity, Height mean_height
) {
    const auto move = [](int32_t value, int32_t speed) {
        return static_cast<int32_t>(static_cast<uint32_t>(value) + static_cast<uint32_t>(speed));
    };
    position.x = move(position.x, velocity.x);
    position.y = move(position.y, velocity.y);
    position.z = move(position.z, velocity.z);
    const auto floor = mean_height(position) * fixed_unit;
    if (position.y <= floor) {
        position.y = floor;
        velocity = {};
    } else if (position.y < sea_level * fixed_unit) {
        velocity = {0, wreck_sink_speed, 0};
        return floor == 0;
    } else {
        velocity.y = static_cast<int32_t>(
            static_cast<uint32_t>(velocity.y) - static_cast<uint32_t>(gravity)
        );
    }
    return false;
}

/// Offsets the centre within the middle half of the current picture. Only
/// whole units change, and a vertical pixel spans two world units.
///
/// @param[in,out] point feature centre in 16.16 units
/// @param frame current frame, before the picture advances
/// @param draw supplies one 15-bit draw for X, then one for Y
template <class Point, class Frame, class Draw>
void smoke_position(Point& point, const Frame& frame, Draw draw) {
    const auto offset = [&](uint16_t size) {
        constexpr int32_t range = 1 << 15;
        return draw() * (size / 2) / range + size / 4;
    };
    const auto shift = [](int32_t value, int32_t delta) {
        return static_cast<int32_t>(
            static_cast<uint32_t>(value) + static_cast<uint32_t>(delta) * fixed_unit
        );
    };
    point.x = shift(point.x, offset(static_cast<uint16_t>(frame.width)) - frame.origin_x);
    point.y = shift(point.y, 2 * (frame.origin_y - offset(static_cast<uint16_t>(frame.height))));
}

} // namespace oa::sim::features_shared
