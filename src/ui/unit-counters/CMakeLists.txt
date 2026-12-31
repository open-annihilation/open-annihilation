# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The figures over a unit's health bar (ui.unit-counters). The counts are the caller's.
oa_add_module_library(oa-ui-unit-counters src/unit_counters.cpp)

if(BUILD_TESTING)
  oa_add_module_test(ui-unit-counters tests/unit_counters_test.cpp
    PRIVATE oa-ui-unit-counters oa-test-support)
endif()
