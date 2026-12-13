// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Air strike and air-to-ground orders. This prints the names that are not implemented yet.

#include "oa/kingdoms/sim/orders/air_strike.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

int main() {
    using oa::kingdoms::sim::orders::air_strike_not_implemented;
    std::printf("not implemented %zu\n", air_strike_not_implemented.size());
    for (const std::string_view name : air_strike_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(air_strike_not_implemented.size() == 2);
    return oa::test::check_exit_status();
}
