# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_map_runtime LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-map-runtime src/map_runtime.cpp src/feature_defs.cpp
  PUBLIC oa-formats-tnt oa-formats-gaf oa-data-unit-definitions oa-sim-visibility-state
    oa-core-types oa-formats-tdf
  PRIVATE oa-base-game-math oa-base-text oa-data-defs-shared oa-sim-occupancy-shared
    oa-data-feature-defs)
if(TARGET oa-options)
 target_link_libraries(oa-sim-map-runtime PUBLIC oa-options)
endif()
if(BUILD_TESTING)
 oa_add_module_test(map-runtime tests/map_runtime_test.cpp PRIVATE oa-sim-map-runtime)
 oa_add_module_test(feature-defs tests/feature_defs_test.cpp PRIVATE oa-sim-map-runtime)
endif()
