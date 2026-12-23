# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-air
  src/goal.cpp
  src/driver.cpp
  src/flight.cpp)
add_library(oa::sim::air ALIAS oa-sim-air)
target_include_directories(oa-sim-air PUBLIC include)
target_link_libraries(oa-sim-air PUBLIC oa-sim-air-flight-shared oa-sim-air-goal-shared oa-core-types oa-base-game-math oa-sim-unit-movement oa-sim-ground-orders oa-options)
target_compile_features(oa-sim-air PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-air-descent-test tests/descent_test.cpp)
  target_link_libraries(oa-air-descent-test PRIVATE oa-sim-air oa-test-support)
  add_test(NAME air-descent COMMAND oa-air-descent-test)
  add_executable(oa-air-air-test tests/air_test.cpp)
  target_link_libraries(oa-air-air-test PRIVATE oa-sim-air)
  add_test(NAME air-air COMMAND oa-air-air-test)
  add_executable(oa-air-goal-test tests/goal_test.cpp)
  target_link_libraries(oa-air-goal-test PRIVATE oa-sim-air oa-test-support)
  add_test(NAME air-goal COMMAND oa-air-goal-test)
endif()
