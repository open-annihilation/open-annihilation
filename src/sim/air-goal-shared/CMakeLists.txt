# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-air-goal-shared INTERFACE)
add_library(oa::sim::air_goal_shared ALIAS oa-sim-air-goal-shared)
target_include_directories(oa-sim-air-goal-shared INTERFACE include)
target_compile_features(oa-sim-air-goal-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-air-goal-shared INTERFACE oa::base::game_math oa-options)

if(BUILD_TESTING)
  add_executable(oa-sim-air-goal-shared-test tests/shape_test.cpp)
  target_link_libraries(oa-sim-air-goal-shared-test PRIVATE oa-sim-air-goal-shared oa-test-support)
  add_test(NAME sim-air-goal-shared-shape COMMAND oa-sim-air-goal-shared-test)
endif()
