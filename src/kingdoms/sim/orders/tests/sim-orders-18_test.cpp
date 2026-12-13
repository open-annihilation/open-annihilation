// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placement orders. Prints the names that are not implemented yet.

#include "oa/kingdoms/sim/orders/placement.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

int main() {
    using oa::kingdoms::sim::orders::placement_not_implemented;
    std::printf("not implemented %zu\n", placement_not_implemented.size());
    for (const std::string_view name : placement_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(placement_not_implemented.size() == 1);
    return oa::test::check_exit_status();
}
