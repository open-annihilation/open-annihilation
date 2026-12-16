// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#ifndef OA_KINGDOMS_CORE_COMBAT_ENERGY_H
#define OA_KINGDOMS_CORE_COMBAT_ENERGY_H

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/point.h"

#ifdef __cplusplus
namespace oa::kingdoms {
#endif

#pragma pack(push, 1)

/// One moving build sparkle.
typedef struct KingdomsEnergyParticle {
    oa_ref32 owner;
    KingdomsPoint position;
    int32_t step;
    int32_t limit;
    KingdomsFeatureCursor cursor;
} KingdomsEnergyParticle;

/// A node in an emitter's circular chain.
typedef struct KingdomsEnergyNode {
    oa_ref32 next;
    oa_ref32 previous;
    KingdomsEnergyParticle particle;
} KingdomsEnergyNode;

/// Each emitter caps its own live count.
typedef struct KingdomsEnergyEmitter {
    oa_ref32 methods;
    oa_ref32 allocator;
    oa_ref32 head;
    uint32_t live;
    uint32_t capacity;
    oa_ref32 owner;
    int32_t radius;
    int32_t span;
} KingdomsEnergyEmitter;

#pragma pack(pop)

OA_ASSERT_SIZE(KingdomsEnergyParticle, 36);
OA_ASSERT_OFFSET(KingdomsEnergyParticle, owner, 0);
OA_ASSERT_OFFSET(KingdomsEnergyParticle, position, 4);
OA_ASSERT_OFFSET(KingdomsEnergyParticle, step, 16);
OA_ASSERT_OFFSET(KingdomsEnergyParticle, limit, 20);
OA_ASSERT_OFFSET(KingdomsEnergyParticle, cursor, 24);

OA_ASSERT_SIZE(KingdomsEnergyNode, 44);
OA_ASSERT_OFFSET(KingdomsEnergyNode, next, 0);
OA_ASSERT_OFFSET(KingdomsEnergyNode, previous, 4);
OA_ASSERT_OFFSET(KingdomsEnergyNode, particle, 8);

OA_ASSERT_SIZE(KingdomsEnergyEmitter, 32);
OA_ASSERT_OFFSET(KingdomsEnergyEmitter, methods, 0);
OA_ASSERT_OFFSET(KingdomsEnergyEmitter, allocator, 4);
OA_ASSERT_OFFSET(KingdomsEnergyEmitter, head, 8);
OA_ASSERT_OFFSET(KingdomsEnergyEmitter, live, 12);
OA_ASSERT_OFFSET(KingdomsEnergyEmitter, capacity, 16);
OA_ASSERT_OFFSET(KingdomsEnergyEmitter, owner, 20);
OA_ASSERT_OFFSET(KingdomsEnergyEmitter, radius, 24);
OA_ASSERT_OFFSET(KingdomsEnergyEmitter, span, 28);

#ifdef __cplusplus
} // namespace oa::kingdoms
#endif

#endif
