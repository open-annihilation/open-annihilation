// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The wind group declares no routine. WindChange is not in the shared call table.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/sim/unit_script.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>

void check_wind() {
    using namespace oa::kingdoms::sim::script::wind;
    using oa::sim::unit_script::ScriptFunction;
    using oa::sim::unit_script::script_function_count;
    using oa::sim::unit_script::script_function_name;
    std::printf("wind=%s\n", wind_change_name);
    OA_CHECK(not_implemented_routines().empty());
    OA_CHECK(std::strcmp(wind_change_name, "WindChange") == 0);
    for (std::size_t i = 0; i < script_function_count; ++i) {
        const auto function = static_cast<ScriptFunction>(i);
        OA_CHECK(std::strcmp(script_function_name(function), wind_change_name) != 0);
    }
}
