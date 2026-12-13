# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The checksum of a unit's script file. The records are the caller's.
cmake_minimum_required(VERSION 3.24)
project(oa_sim_script_checksum LANGUAGES CXX)
include(CTest)
add_library(oa-sim-script-checksum INTERFACE)
add_library(oa::sim::script_checksum ALIAS oa-sim-script-checksum)
target_include_directories(oa-sim-script-checksum INTERFACE include)
target_compile_features(oa-sim-script-checksum INTERFACE cxx_std_20)
if(TARGET oa-options)
  target_link_libraries(oa-sim-script-checksum INTERFACE oa-options)
endif()
target_link_libraries(oa-sim-script-checksum INTERFACE oa-formats-tdf)
if(BUILD_TESTING)
  add_executable(oa-sim-script-checksum-test tests/script_checksum_test.cpp)
  target_link_libraries(oa-sim-script-checksum-test PRIVATE oa-sim-script-checksum oa-test-support)
  add_test(NAME sim-script-checksum COMMAND oa-sim-script-checksum-test)
endif()
