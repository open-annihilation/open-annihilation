// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The wind group declares no routine. The script name is WindChange.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>

void check_wind() {
    using namespace oa::kingdoms::sim::script::wind;
    std::printf("wind=%s\n", wind_change_name);
    OA_CHECK(not_implemented_routines().empty());
    OA_CHECK(std::strcmp(wind_change_name, "WindChange") == 0);
}
