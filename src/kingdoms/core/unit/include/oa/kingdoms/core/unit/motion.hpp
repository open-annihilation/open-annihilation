// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/layout.h"

#include <cstdint>

namespace oa::kingdoms::sim::movement {

#pragma pack(push, 1)

/// Motion of one unit. The unit names it. A navigator word of 0 is no navigator.
///
/// The damped triple is scaled and then banked. The stamp is the tick this
/// motion last met a class window. The due word is the tick an order may run.
/// Bits 0 and 1 of the flags are the move mode. Bit 2 is blocked. Bit 3 is the
/// first block. Bit 11 is on a road. Bit 12 is under the sea.
struct Motion {
    uint32_t navigator{};
    uint32_t movement_class{};
    int32_t along{};
    int32_t cross{};
    int32_t lateral{};
    int32_t damped_x{};
    int32_t damped_y{};
    int32_t damped_z{};
    int32_t speed{};
    int16_t turn{};
    /// Degree count last given to a turn script.
    int16_t started_degrees{};
    uint32_t stamp{};
    uint32_t moved_tick{};
    uint32_t due{};
    /// Heading to take once the unit has stopped and the stop bit is set.
    int16_t rest_heading{};
    uint16_t flags{};
};

OA_ASSERT_SIZE(Motion, 0x38);
OA_ASSERT_OFFSET(Motion, navigator, 0x00);
OA_ASSERT_OFFSET(Motion, movement_class, 0x04);
OA_ASSERT_OFFSET(Motion, along, 0x08);
OA_ASSERT_OFFSET(Motion, cross, 0x0c);
OA_ASSERT_OFFSET(Motion, lateral, 0x10);
OA_ASSERT_OFFSET(Motion, damped_x, 0x14);
OA_ASSERT_OFFSET(Motion, damped_y, 0x18);
OA_ASSERT_OFFSET(Motion, damped_z, 0x1c);
OA_ASSERT_OFFSET(Motion, speed, 0x20);
OA_ASSERT_OFFSET(Motion, turn, 0x24);
OA_ASSERT_OFFSET(Motion, started_degrees, 0x26);
OA_ASSERT_OFFSET(Motion, stamp, 0x28);
OA_ASSERT_OFFSET(Motion, moved_tick, 0x2c);
OA_ASSERT_OFFSET(Motion, due, 0x30);
OA_ASSERT_OFFSET(Motion, rest_heading, 0x34);
OA_ASSERT_OFFSET(Motion, flags, 0x36);

#pragma pack(pop)

} // namespace oa::kingdoms::sim::movement
