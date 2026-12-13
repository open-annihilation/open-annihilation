// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit-value group declares no routine. The highest selector is 46.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/test/check.hpp"

#include <cstdio>

void check_values() {
    using namespace oa::kingdoms::sim::script::values;
    std::printf("last_unit_value=%d\n", last_unit_value);
    OA_CHECK(not_implemented_routines().empty());
    OA_CHECK(last_unit_value == 46);
}
