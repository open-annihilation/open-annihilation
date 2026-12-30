// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Compiled as C++20. The same checks pin a probe record.
#include "oa/base/layout.h"

#include <cstdint>
#include <type_traits>

struct LayoutProbe {
    uint32_t value{};
    uint8_t mark{};
};

OA_ASSERT_SIZE(LayoutProbe, 8);
OA_ASSERT_OFFSET(LayoutProbe, value, 0);
OA_ASSERT_OFFSET(LayoutProbe, mark, 4);

static_assert(std::is_standard_layout_v<LayoutProbe>);

int main() {
    LayoutProbe probe{};
    return probe.value == 0 && probe.mark == 0 ? 0 : 1;
}
