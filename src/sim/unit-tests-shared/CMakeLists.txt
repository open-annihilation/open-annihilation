# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-unit-tests-shared src/arguments.cpp
  PUBLIC oa-formats-tdf
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(sim-unit-rules tests/unit_rules_test.cpp
    PRIVATE oa-sim-unit-tests-shared oa-test-support oa-options)
endif()
