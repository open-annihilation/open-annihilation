# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_spatial_state LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-spatial-state src/spatial.cpp src/cell_classifier.cpp
  PUBLIC oa-core-types oa-base-game-math
  PRIVATE oa-sim-occupancy-shared)
if(TARGET oa-options)
  target_link_libraries(oa-sim-spatial-state PUBLIC oa-options)
endif()
if(BUILD_TESTING)
  oa_add_module_test(spatial-state tests/spatial_test.cpp PRIVATE oa-sim-spatial-state)
  oa_add_module_test(spatial-plot-layers tests/plot_layers_test.cpp
    PRIVATE oa-sim-spatial-state oa-test-match)
  oa_add_module_test(cell-classifier tests/cell_classifier_test.cpp PRIVATE oa-sim-spatial-state)
  oa_add_module_test(spatial-plot-access tests/plot_access_test.cpp
    PRIVATE oa-sim-spatial-state oa-test-support)
endif()
