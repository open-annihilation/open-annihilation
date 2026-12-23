# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The sea occupy code a unit's script hears. The records are the caller's.
cmake_minimum_required(VERSION 3.24)
project(oa_sim_occupy LANGUAGES CXX)
include(CTest)
add_library(oa-sim-occupy INTERFACE)
add_library(oa::sim::occupy ALIAS oa-sim-occupy)
target_include_directories(oa-sim-occupy INTERFACE include)
target_compile_features(oa-sim-occupy INTERFACE cxx_std_20)
target_link_libraries(oa-sim-occupy INTERFACE oa-base-game-math)
if(TARGET oa-options)
  target_link_libraries(oa-sim-occupy INTERFACE oa-options)
endif()
if(BUILD_TESTING)
  add_executable(oa-sim-occupy-test tests/occupy_test.cpp)
  target_link_libraries(oa-sim-occupy-test PRIVATE oa-sim-occupy oa-test-support)
  add_test(NAME sim-occupy COMMAND oa-sim-occupy-test)
endif()
