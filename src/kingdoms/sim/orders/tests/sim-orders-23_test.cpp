// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The reach comparison formation orders use. This prints the names that are not implemented yet.

#include "oa/kingdoms/sim/orders/order_reach.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

int main() {
    using oa::kingdoms::sim::orders::order_reach_not_implemented;
    std::printf("not implemented %zu\n", order_reach_not_implemented.size());
    for (const std::string_view name : order_reach_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(order_reach_not_implemented.size() == 0);
    return oa::test::check_exit_status();
}
