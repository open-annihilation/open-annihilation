// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit registers no routine.

#include "oa/kingdoms/sim/economy.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

int main() {
    const auto names = oa::kingdoms::sim::economy::pool::not_implemented();
    std::printf("not implemented %zu\n", names.size());
    for (const std::string_view name : names) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(names.empty());
    return oa::test::check_exit_status();
}
