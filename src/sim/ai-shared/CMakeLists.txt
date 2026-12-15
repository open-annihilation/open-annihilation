# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Computer-player steps over a record the caller supplies. The record type is
# the stride. The caller supplies field access, the bonuses that differ, and
# any draw.
add_library(oa-sim-ai-shared INTERFACE)
add_library(oa::sim::ai_shared ALIAS oa-sim-ai-shared)
target_include_directories(oa-sim-ai-shared INTERFACE include)
target_compile_features(oa-sim-ai-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-ai-shared INTERFACE oa-options oa-base-game-math)
if(BUILD_TESTING)
  add_executable(oa-sim-ai-shared-test tests/shape_test.cpp)
  target_link_libraries(oa-sim-ai-shared-test PRIVATE oa-sim-ai-shared oa-test-support
    oa-core-types)
  add_test(NAME sim-ai-shared-shape COMMAND oa-sim-ai-shared-test)
  add_executable(oa-sim-ai-slots-test tests/slots_test.cpp)
  target_link_libraries(oa-sim-ai-slots-test PRIVATE oa-sim-ai-shared oa-test-support)
  add_test(NAME sim-ai-slots COMMAND oa-sim-ai-slots-test)
endif()
