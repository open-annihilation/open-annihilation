# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_visibility_state LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-visibility-state src/visibility.cpp PUBLIC oa-core-types oa-sim-sight)
if(TARGET oa-options)
 target_link_libraries(oa-sim-visibility-state PUBLIC oa-options)
endif()
if(BUILD_TESTING)
 oa_add_module_test(visibility-state tests/visibility_test.cpp PRIVATE oa-sim-visibility-state)
endif()
