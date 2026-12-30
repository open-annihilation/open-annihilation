# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A hit told to another seat, the percentage a killed unit reports, and the
# moment an order loses the unit it was watching. The records are the caller's.
cmake_minimum_required(VERSION 3.24)
project(oa_sim_unit_events LANGUAGES CXX)
include(CTest)
add_library(oa-sim-unit-events INTERFACE)
add_library(oa::sim::unit_events ALIAS oa-sim-unit-events)
target_include_directories(oa-sim-unit-events INTERFACE include)
target_compile_features(oa-sim-unit-events INTERFACE cxx_std_20)
if(TARGET oa-options)
  target_link_libraries(oa-sim-unit-events INTERFACE oa-options)
endif()
if(BUILD_TESTING)
  oa_add_module_test(unit-events tests/unit_events_test.cpp
    PRIVATE oa-sim-unit-events oa-test-support)
  oa_add_module_test(unit-events-carry tests/carry_test.cpp
    PRIVATE oa-sim-unit-events oa-test-support)
endif()
