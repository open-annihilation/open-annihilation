# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_script_state LANGUAGES CXX)

include(CTest)

oa_add_module_library(oa-sim-script-state src/script_state.cpp)
if(TARGET oa-options)
  target_link_libraries(oa-sim-script-state PUBLIC oa-options)
endif()

if(BUILD_TESTING)
  oa_add_module_test(script-state tests/script_state_test.cpp PRIVATE oa-sim-script-state)
endif()
