# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-occupancy-shared INTERFACE)
add_library(oa::sim::occupancy_shared ALIAS oa-sim-occupancy-shared)
target_include_directories(oa-sim-occupancy-shared INTERFACE include)
target_compile_features(oa-sim-occupancy-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-occupancy-shared INTERFACE oa-options)

if(BUILD_TESTING)
  # Kingdoms' landing test runs the same recorded landings.
  add_library(oa-sim-occupancy-shared-test-cases INTERFACE)
  add_library(oa::sim::occupancy_shared_test_cases ALIAS oa-sim-occupancy-shared-test-cases)
  target_include_directories(oa-sim-occupancy-shared-test-cases INTERFACE tests)

  add_executable(oa-sim-occupancy-shared-test tests/occupancy_test.cpp)
  target_link_libraries(oa-sim-occupancy-shared-test PRIVATE oa-sim-occupancy-shared oa-test-support)
  add_test(NAME sim-occupancy-shared COMMAND oa-sim-occupancy-shared-test)
endif()
