// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#ifndef OA_KINGDOMS_CORE_COMBAT_POINT_H
#define OA_KINGDOMS_CORE_COMBAT_POINT_H

#include "oa/base/layout.h"

#include <stdint.h>

#ifdef __cplusplus
namespace oa::kingdoms {
#endif

#pragma pack(push, 1)

#ifdef __cplusplus
#define OA_KINGDOMS_POINT_ZERO = 0
#else
#define OA_KINGDOMS_POINT_ZERO
#endif

/* A position or displacement in signed 16.16 units. */
typedef struct KingdomsPoint {
    int32_t x OA_KINGDOMS_POINT_ZERO;
    int32_t y OA_KINGDOMS_POINT_ZERO;
    int32_t z OA_KINGDOMS_POINT_ZERO;
} KingdomsPoint;

OA_ASSERT_SIZE(KingdomsPoint, 0xc);
OA_ASSERT_OFFSET(KingdomsPoint, x, 0x0);
OA_ASSERT_OFFSET(KingdomsPoint, y, 0x4);
OA_ASSERT_OFFSET(KingdomsPoint, z, 0x8);

#undef OA_KINGDOMS_POINT_ZERO

#pragma pack(pop)

#ifdef __cplusplus
} // namespace oa::kingdoms
#endif

#endif
