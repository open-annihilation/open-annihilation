# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_unit_spawn LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-unit-spawn src/spawn.cpp src/legacy_views.cpp
  PUBLIC oa-sim-spatial-state oa-sim-simulation-state
  PRIVATE oa::sim::unit_slots_shared oa-sim-unit-events oa-base-game-math)
if(TARGET oa-options)
  target_link_libraries(oa-sim-unit-spawn PUBLIC oa-options)
endif()
if(BUILD_TESTING)
  oa_add_module_test(unit-spawn tests/spawn_test.cpp PRIVATE oa-sim-unit-spawn)
  oa_add_module_test(unit-capacity tests/capacity_test.cpp PRIVATE oa-sim-unit-spawn)
endif()
oa_add_module_library(oa-sim-unit-spawn-runtime src/runtime.cpp
  PUBLIC oa-sim-unit-spawn oa-data-unit-definitions oa-formats-objects3d oa-formats-cob
    oa-data-content-shims
  PRIVATE oa-data-defs)
if(TARGET oa-options)
  target_link_libraries(oa-sim-unit-spawn-runtime PUBLIC oa-options)
endif()
if(BUILD_TESTING)
  oa_add_module_test(unit-runtime tests/runtime_test.cpp PRIVATE oa-sim-unit-spawn-runtime)
endif()
