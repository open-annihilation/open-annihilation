# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_script_vm LANGUAGES CXX)

include(CTest)

oa_add_module_library(oa-sim-script-vm
  src/hardened_program.cpp src/hardened_vm.cpp src/script_vm.cpp
  PUBLIC oa-sim-script-state
  PRIVATE oa-base-game-math)
if(TARGET oa-options)
  target_link_libraries(oa-sim-script-vm PUBLIC oa-options)
endif()

if(BUILD_TESTING)
  oa_add_module_test(script-vm tests/script_vm_test.cpp PRIVATE oa-sim-script-vm)
  oa_add_module_test(script-vm-hardened tests/hardened_test.cpp PRIVATE oa-sim-script-vm)
  oa_add_module_test(script-vm-tick-context tests/tick_context_test.cpp PRIVATE oa-sim-script-vm)

  add_executable(oa-script-vm-record-shape tests/record_shape_test.cpp)
  target_link_libraries(oa-script-vm-record-shape PRIVATE oa-sim-script-vm)
  add_test(NAME script-vm-record-shape COMMAND oa-script-vm-record-shape)
endif()
