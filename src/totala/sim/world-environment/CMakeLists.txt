# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_world_environment LANGUAGES CXX)
include(CTest)
include("${open_annihilation_SOURCE_DIR}/cmake/OaOptions.cmake")
oa_add_module_library(oa-sim-world-environment src/wind.cpp src/sea.cpp src/meteor.cpp
  PUBLIC oa-sim-unit-movement oa-base-game-math oa-core-types oa-sim-meteor
  PRIVATE oa-sim-occupy)
if(TARGET oa-options)
 target_link_libraries(oa-sim-world-environment PUBLIC oa-options)
endif()
if(BUILD_TESTING)
 oa_add_module_test(world-environment tests/wind_test.cpp PRIVATE oa-sim-world-environment)
 oa_add_module_test(world-environment-shared-wind tests/shared_wind_test.cpp
   PRIVATE oa-sim-world-environment)
 add_executable(oa-meteor-test tests/meteor_test.cpp)
 target_link_libraries(oa-meteor-test PRIVATE oa-base-text oa-sim-world-environment)
 add_test(NAME world-meteors COMMAND oa-meteor-test)
endif()
