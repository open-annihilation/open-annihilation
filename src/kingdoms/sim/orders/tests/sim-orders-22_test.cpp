// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build, move, and activity. Prints the names that are not implemented yet.

#include "oa/kingdoms/sim/orders/issue_orders.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

int main() {
    using oa::kingdoms::sim::orders::issue_orders_not_implemented;
    std::printf("not implemented %zu\n", issue_orders_not_implemented.size());
    for (const std::string_view name : issue_orders_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(issue_orders_not_implemented.size() == 3);
    return oa::test::check_exit_status();
}
