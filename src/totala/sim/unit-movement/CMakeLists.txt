# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_unit_movement LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-unit-movement src/movement.cpp src/terrain.cpp src/local_flow.cpp
  PUBLIC oa-formats-tnt oa-formats-objects3d oa-base-game-math
  PRIVATE oa-core-types oa-sim-air-flight-shared oa::sim::occupancy_shared)
include("${open_annihilation_SOURCE_DIR}/cmake/OaOptions.cmake")
if(TARGET oa-options)
  target_link_libraries(oa-sim-unit-movement PUBLIC oa-options)
endif()
if(BUILD_TESTING)
  oa_add_module_test(unit-local-flow tests/local_flow_test.cpp
    PRIVATE oa-sim-unit-movement oa-test-support)
  oa_add_module_test(unit-local-flow-steering tests/local_flow_steering_test.cpp
    PRIVATE oa-sim-unit-movement oa-sim-ground-orders oa-test-support)
  oa_add_module_test(unit-local-flow-queue tests/local_flow_queue_test.cpp
    PRIVATE oa-sim-unit-movement oa-sim-ground-orders oa-test-support)
  oa_add_module_test(unit-local-flow-recovery-yield tests/local_flow_recovery_yield_test.cpp
    PRIVATE oa-sim-unit-movement oa-sim-ground-orders oa-test-support)
  oa_add_module_test(unit-local-flow-cell-escape tests/local_flow_cell_escape_test.cpp
    PRIVATE oa-sim-unit-movement oa-test-support)
  oa_add_module_test(unit-movement tests/movement_test.cpp PRIVATE oa-sim-unit-movement)
  oa_add_module_test(unit-terrain tests/terrain_test.cpp PRIVATE oa-sim-unit-movement)
endif()
