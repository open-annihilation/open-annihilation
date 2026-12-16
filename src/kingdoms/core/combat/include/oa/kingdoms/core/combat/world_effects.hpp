// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/point.h"

namespace oa::kingdoms {

#pragma pack(push, 1)

/// A pooled explosion and its independently timed light.
struct KingdomsWorldEffect {
    KingdomsFeatureCursor cursor{};
    KingdomsPoint position{};
    uint32_t start{};
    int32_t light{};
    uint8_t timed{};
    oa_ref32 next{};
};

/// The manager links up to 300 simultaneous effects in the order seen by the display.
struct KingdomsWorldEffectList {
    KingdomsWorldEffect nodes[300]{};
    oa_ref32 active{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(KingdomsWorldEffect, 37);
OA_ASSERT_OFFSET(KingdomsWorldEffect, cursor, 0);
OA_ASSERT_OFFSET(KingdomsWorldEffect, position, 12);
OA_ASSERT_OFFSET(KingdomsWorldEffect, start, 24);
OA_ASSERT_OFFSET(KingdomsWorldEffect, light, 28);
OA_ASSERT_OFFSET(KingdomsWorldEffect, timed, 32);
OA_ASSERT_OFFSET(KingdomsWorldEffect, next, 33);

OA_ASSERT_SIZE(KingdomsWorldEffectList, 0x2b60);
OA_ASSERT_OFFSET(KingdomsWorldEffectList, nodes, 0);
OA_ASSERT_OFFSET(KingdomsWorldEffectList, active, 0x2b5c);

} // namespace oa::kingdoms
