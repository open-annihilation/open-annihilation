# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Selecting units over a record the caller supplies. The record type is the
# stride. The caller supplies field access, the selected bit, the type-bit
# words and which units may be chosen.
add_library(oa-sim-selection-shared INTERFACE)
add_library(oa::sim::selection_shared ALIAS oa-sim-selection-shared)
target_include_directories(oa-sim-selection-shared INTERFACE include)
target_compile_features(oa-sim-selection-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-selection-shared INTERFACE oa-base-game-math oa-options)
if(BUILD_TESTING)
  add_executable(oa-sim-selection-shared-test tests/shape_test.cpp)
  target_link_libraries(oa-sim-selection-shared-test PRIVATE oa-sim-selection-shared oa-test-support)
  add_test(NAME sim-selection-shape COMMAND oa-sim-selection-shared-test)
endif()
