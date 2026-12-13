// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Units gathered near a point for an order. This prints the names that are not implemented yet.

#include "oa/kingdoms/sim/orders/nearby_units.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

int main() {
    using oa::kingdoms::sim::orders::nearby_units_not_implemented;
    std::printf("not implemented %zu\n", nearby_units_not_implemented.size());
    for (const std::string_view name : nearby_units_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(nearby_units_not_implemented.size() == 2);
    return oa::test::check_exit_status();
}
