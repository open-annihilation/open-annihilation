// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The reach formation orders compare. Each reach below is a literal.

#include "oa/kingdoms/sim/orders/order_reach.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using oa::kingdoms::sim::orders::order_reach_not_implemented;
using oa::kingdoms::sim::orders::sim_order_axis_reach;

struct Reach {
    int32_t x = 0;
    int32_t z = 0;
    int32_t want = 0;
};

void check_names() {
    std::printf("not implemented %zu\n", order_reach_not_implemented.size());
    for (const std::string_view name : order_reach_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(order_reach_not_implemented.size() == 0);
}

void check_reach() {
    const Reach cases[] = {
        {0, 0, 0},
        {1, 0, 1},
        {0, 1, 1},
        {4, 1, 4},
        {8, 4, 9},
        {4, 8, 9},
        {8, 8, 10},
        {5, 5, 6},
        {6, 5, 7},
        {7, 3, 7},
        {100, 7, 101},
        {3, 3, 3},
        {-1, -1, 1},
        {1, -1, 1},
        {-1, 1, 1},
        {-8, 4, 9},
        {4, -8, 9},
        {-8, -4, 9},
        {-4, -8, 9},
        {-7, 3, 7},
        {7, -3, 7},
        {32767, 5, 32768},
        {-32768, 4, 32769},
        {-65535, 65535, 81918},
        {65535, -65535, 81918},
        {65535, 4, 65536},
        {-65535, -4, 65536},
        {2147483647, 4, -2147483648},
        {2147483647, 2147483647, -1610612738},
        {-2147483648, 0, -536870912},
        {0, -2147483648, -536870912},
        {-2147483648, -2147483648, 1610612736},
        {-2147483648, 1, -536870911},
        {5, -2147483648, -536870907},
        {1, 4, 4},
        {9, 8, 11},
        {-9, 8, 11},
        {12, 7, 13},
        {2, 2, 2},
        {-2, 6, 6},
        {-1073741825, 0, 1073741825},
        {-1073741824, 0, 1073741824},
        {-1073741823, 0, 1073741823},
        {1073741824, 3, 1073741824},
        {-2147483647, 1, 2147483647},
        {2147483647, -4, -2147483648},
        {8, 7, 9},
        {7, 8, 9},
        {-6, -6, 7},
    };
    std::printf("reach %zu\n", sizeof cases / sizeof cases[0]);
    for (const Reach& item : cases) {
        const int32_t got = sim_order_axis_reach(item.x, item.z);
        if (got != item.want) {
            std::printf(
                "%d %d -> %d\n",
                static_cast<int>(item.x),
                static_cast<int>(item.z),
                static_cast<int>(got)
            );
        }
        OA_CHECK(got == item.want);
    }
}

} // namespace

int main() {
    check_names();
    check_reach();
    return oa::test::check_exit_status();
}
