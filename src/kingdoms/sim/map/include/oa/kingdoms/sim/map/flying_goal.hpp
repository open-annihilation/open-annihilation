// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/map/cells.hpp"

namespace oa::kingdoms::sim::map {

#pragma pack(push, 1)

/// A target goal, with the shorter sliding goal and the save image named separately.
/// The map and movement names for each field share its storage.
struct FlyingGoal {
    FlyingGoal() noexcept = default;

    struct Owner {
        oa_ref32 kind{};
        oa_ref32 order{};
    };

    /// A moving point. Only the horizontal coordinates advance each tick.
    struct Seek {
        Owner owner{};
        uint16_t flags{};
        CellPoint point{};
        CellPoint step{};
        uint16_t hold{};
        uint16_t heading{};
        uint16_t carried_after_heading{};
        oa_ref32 unit{};
    };

    /// A save puts the unit slots ahead of the flags. Each slot is resolved
    /// together with the next two bytes. Prefix and link words are saved as zero.
    struct Saved {
        uint8_t prefix[8]{};
        uint16_t held_slot{};
        oa_ref32 link_words[4]{};
        uint16_t bound_slot{};
        uint16_t flags{};
        int16_t along{};  ///< arrival radius
        int16_t across{}; ///< altitude
        int16_t spare{};  ///< bearing
        int16_t range{};  ///< query point
        int32_t x{};
        int32_t y{};
        int32_t z{};
        int32_t tail{}; ///< stand-off
    };

    union {
        Owner owner{};
        uint8_t carried_prefix[8];
    };

    uint16_t flags{};

    union {
        int16_t arrival_radius{};
        int16_t arrive_radius;
    };

    union {
        int16_t altitude{};
        int16_t height_bias;
        int16_t rise;
    };

    union {
        uint16_t bearing{};
        uint16_t stored_heading;
        int16_t heading_bias;
    };

    union {
        int16_t query_point{};
        int16_t piece;
    };

    union {
        oa_ref32 unit{};
        oa_ref32 plain_unit;
    };

    /// The link holds the followed unit between its head and the remaining words.
    uint8_t block_after_unit[4]{};

    union {
        oa_ref32 target{};
        oa_ref32 carried_unit;
    };

    uint8_t link_rest[8]{};

    /// Target position and stand-off in 16.16.
    union {
        int32_t position_x{};
        int32_t x;
    };

    union {
        int32_t position_y{};
        int32_t y;
    };

    union {
        int32_t position_z{};
        int32_t z;
    };

    union {
        int32_t stand_off{};
        int32_t magnitude;
    };
};

#pragma pack(pop)

OA_ASSERT_SIZE(FlyingGoal::Owner, 8);
OA_ASSERT_OFFSET(FlyingGoal::Owner, kind, 0);
OA_ASSERT_OFFSET(FlyingGoal::Owner, order, 4);
OA_ASSERT_SIZE(FlyingGoal::Seek, 0x2c);
OA_ASSERT_OFFSET(FlyingGoal::Seek, owner, 0);
OA_ASSERT_OFFSET(FlyingGoal::Seek, flags, 8);
OA_ASSERT_OFFSET(FlyingGoal::Seek, point, 0xa);
OA_ASSERT_OFFSET(FlyingGoal::Seek, step, 0x16);
OA_ASSERT_OFFSET(FlyingGoal::Seek, hold, 0x22);
OA_ASSERT_OFFSET(FlyingGoal::Seek, heading, 0x24);
OA_ASSERT_OFFSET(FlyingGoal::Seek, carried_after_heading, 0x26);
OA_ASSERT_OFFSET(FlyingGoal::Seek, unit, 0x28);
OA_ASSERT_SIZE(FlyingGoal, 0x36);
OA_ASSERT_OFFSET(FlyingGoal, owner, 0x0);
OA_ASSERT_OFFSET(FlyingGoal, carried_prefix, 0x0);
OA_ASSERT_OFFSET(FlyingGoal, flags, 0x8);
OA_ASSERT_OFFSET(FlyingGoal, arrival_radius, 0xa);
OA_ASSERT_OFFSET(FlyingGoal, arrive_radius, 0xa);
OA_ASSERT_OFFSET(FlyingGoal, altitude, 0xc);
OA_ASSERT_OFFSET(FlyingGoal, height_bias, 0xc);
OA_ASSERT_OFFSET(FlyingGoal, rise, 0xc);
OA_ASSERT_OFFSET(FlyingGoal, bearing, 0xe);
OA_ASSERT_OFFSET(FlyingGoal, stored_heading, 0xe);
OA_ASSERT_OFFSET(FlyingGoal, heading_bias, 0xe);
OA_ASSERT_OFFSET(FlyingGoal, query_point, 0x10);
OA_ASSERT_OFFSET(FlyingGoal, piece, 0x10);
OA_ASSERT_OFFSET(FlyingGoal, unit, 0x12);
OA_ASSERT_OFFSET(FlyingGoal, plain_unit, 0x12);
OA_ASSERT_OFFSET(FlyingGoal, block_after_unit, 0x16);
OA_ASSERT_OFFSET(FlyingGoal, target, 0x1a);
OA_ASSERT_OFFSET(FlyingGoal, carried_unit, 0x1a);
OA_ASSERT_OFFSET(FlyingGoal, link_rest, 0x1e);
OA_ASSERT_OFFSET(FlyingGoal, position_x, 0x26);
OA_ASSERT_OFFSET(FlyingGoal, x, 0x26);
OA_ASSERT_OFFSET(FlyingGoal, position_y, 0x2a);
OA_ASSERT_OFFSET(FlyingGoal, y, 0x2a);
OA_ASSERT_OFFSET(FlyingGoal, position_z, 0x2e);
OA_ASSERT_OFFSET(FlyingGoal, z, 0x2e);
OA_ASSERT_OFFSET(FlyingGoal, stand_off, 0x32);
OA_ASSERT_OFFSET(FlyingGoal, magnitude, 0x32);
OA_ASSERT_OFFSET(FlyingGoal::Saved, prefix, 0);
OA_ASSERT_SIZE(FlyingGoal::Saved, 0x36);
OA_ASSERT_OFFSET(FlyingGoal::Saved, held_slot, 8);
OA_ASSERT_OFFSET(FlyingGoal::Saved, link_words, 0x0a);
OA_ASSERT_OFFSET(FlyingGoal::Saved, bound_slot, 0x1a);
OA_ASSERT_OFFSET(FlyingGoal::Saved, flags, 0x1c);
OA_ASSERT_OFFSET(FlyingGoal::Saved, along, 0x1e);
OA_ASSERT_OFFSET(FlyingGoal::Saved, across, 0x20);
OA_ASSERT_OFFSET(FlyingGoal::Saved, spare, 0x22);
OA_ASSERT_OFFSET(FlyingGoal::Saved, range, 0x24);
OA_ASSERT_OFFSET(FlyingGoal::Saved, x, 0x26);
OA_ASSERT_OFFSET(FlyingGoal::Saved, y, 0x2a);
OA_ASSERT_OFFSET(FlyingGoal::Saved, z, 0x2e);
OA_ASSERT_OFFSET(FlyingGoal::Saved, tail, 0x32);

} // namespace oa::kingdoms::sim::map
