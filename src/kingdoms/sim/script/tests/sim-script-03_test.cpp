// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit-value group declares no routine. Selectors past the shared list
// are still read.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/sim/unit_script.hpp"
#include "oa/test/check.hpp"

#include <cstdio>

void check_values() {
    using namespace oa::kingdoms::sim::script::values;
    using oa::sim::unit_script::UnitValue;
    std::printf("last_unit_value=%d\n", last_unit_value);
    OA_CHECK(not_implemented_routines().empty());
    OA_CHECK(last_unit_value == 46);
    OA_CHECK(static_cast<int32_t>(UnitValue::armored) == 20);
    OA_CHECK(last_unit_value > static_cast<int32_t>(UnitValue::armored));
}
