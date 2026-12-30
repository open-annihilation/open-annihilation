// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Compiled as C11. The shared checks pin a probe record. */
#include "oa/base/layout.h"

#include <stdint.h>

typedef struct LayoutProbe {
    uint32_t value;
    uint8_t mark;
} LayoutProbe;

OA_ASSERT_SIZE(LayoutProbe, 8);
OA_ASSERT_OFFSET(LayoutProbe, value, 0);
OA_ASSERT_OFFSET(LayoutProbe, mark, 4);

int main(void) {
    LayoutProbe probe = {0};
    return probe.value == 0 && probe.mark == 0 ? 0 : 1;
}
