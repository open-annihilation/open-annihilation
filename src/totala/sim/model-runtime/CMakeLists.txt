# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_model_runtime LANGUAGES CXX)
include(CTest)
include("${open_annihilation_SOURCE_DIR}/cmake/OaOptions.cmake")

oa_add_module_library(oa-sim-model-runtime src/instance.cpp src/model_host.cpp
  PUBLIC oa-formats-objects3d oa-sim-script-vm oa-base-game-math oa-options
  PRIVATE oa-sim-piece-query)

if(BUILD_TESTING)
  add_executable(oa-model-runtime-test tests/instance_test.cpp)
  target_link_libraries(oa-model-runtime-test PRIVATE oa-sim-model-runtime)
  add_test(NAME model-runtime-instance COMMAND oa-model-runtime-test)

  add_executable(oa-model-runtime-piece-test tests/piece_values_test.cpp)
  target_link_libraries(oa-model-runtime-piece-test PRIVATE oa-sim-model-runtime oa-test-support)
  add_test(NAME model-runtime-piece-values COMMAND oa-model-runtime-piece-test)
endif()
