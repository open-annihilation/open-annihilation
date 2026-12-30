# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_simulation_state LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-simulation-state src/simulation.cpp
  PUBLIC oa-core-types oa-data-match-rules oa-sim-sight
  PRIVATE oa-sim-order-scheduler)
if(TARGET oa-options)
  target_link_libraries(oa-sim-simulation-state PUBLIC oa-options)
endif()
if(BUILD_TESTING)
  oa_add_module_test(simulation-state tests/simulation_test.cpp PRIVATE oa-sim-simulation-state)
  oa_add_module_test(simulation-state-self-heal tests/self_heal_test.cpp
    PRIVATE oa-sim-simulation-state oa-test-support)
endif()
