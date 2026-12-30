# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_unit_health LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-unit-health src/unit_health.cpp src/paralysis.cpp src/veterancy.cpp
  PUBLIC oa-core-types oa-data-match-rules oa-sim-unit-events
  PRIVATE oa-base-game-math)
if(TARGET oa-options)
  target_link_libraries(oa-sim-unit-health PUBLIC oa-options)
endif()
if(BUILD_TESTING)
  oa_add_module_test(unit-health tests/unit_health_test.cpp PRIVATE oa-sim-unit-health)
  oa_add_module_test(unit-paralysis tests/paralysis_test.cpp PRIVATE oa-sim-unit-health)
  oa_add_module_test(unit-health-veterancy tests/veterancy_test.cpp
    PRIVATE oa-sim-unit-health oa-test-support)
  oa_add_module_test(unit-health-repair-rate tests/repair_rate_test.cpp
    PRIVATE oa-sim-unit-health oa-test-support)
endif()
