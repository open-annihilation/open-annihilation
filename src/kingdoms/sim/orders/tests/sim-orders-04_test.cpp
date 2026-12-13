// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builder squads and the reaction to a nearby unit. Prints the names that are not implemented yet.

#include "oa/kingdoms/sim/orders/builder_squads.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

int main() {
    using oa::kingdoms::sim::orders::builder_squads_not_implemented;
    std::printf("not implemented %zu\n", builder_squads_not_implemented.size());
    for (const std::string_view name : builder_squads_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(builder_squads_not_implemented.size() == 3);
    return oa::test::check_exit_status();
}
