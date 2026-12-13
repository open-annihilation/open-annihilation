// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One effect countdown. Split out so a sight stamp can name the mark byte
// without taking the rest of the tick records.
#pragma once

#include "oa/base/layout.h"

#include <cstdint>

namespace oa::kingdoms::sim::core::tick {

/// Countdown each simulation step decrements. When it is not positive it
/// reloads 7 and flips the toggle. The bytes in front are carried with that
/// object. `mark` is the byte a sight stamp sets when the seat is periodic.
/// The owner of this record is asked to keep that name.
#pragma pack(push, 1)

struct EffectSlot {
    uint8_t carried[0x48]{};
    uint8_t mark{};
    int32_t countdown{};
    uint8_t toggle{};
};

#pragma pack(pop)

OA_ASSERT_OFFSET(EffectSlot, mark, 0x48);
OA_ASSERT_OFFSET(EffectSlot, countdown, 0x49);
OA_ASSERT_OFFSET(EffectSlot, toggle, 0x4d);

} // namespace oa::kingdoms::sim::core::tick
