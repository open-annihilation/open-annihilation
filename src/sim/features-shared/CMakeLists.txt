# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Clearing, placing and replacing a map feature, a dead unit's wreck, and a
# feature's fire, damage and end. Each game supplies an access to its cells,
# definitions and record pool.
add_library(oa-sim-features-shared INTERFACE)
add_library(oa::sim::features_shared ALIAS oa-sim-features-shared)
target_include_directories(oa-sim-features-shared INTERFACE include)
target_compile_features(oa-sim-features-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-features-shared INTERFACE oa-base-game-math oa-options)

if(BUILD_TESTING)
  # Total Annihilation's feature and wreck tests run the same recorded scenes.
  add_library(oa-sim-features-shared-test-cases INTERFACE)
  add_library(oa::sim::features_shared_test_cases ALIAS oa-sim-features-shared-test-cases)
  target_include_directories(oa-sim-features-shared-test-cases INTERFACE tests)

  add_executable(oa-sim-features-shared-test tests/placement_test.cpp)
  target_link_libraries(oa-sim-features-shared-test PRIVATE oa-sim-features-shared
    oa-sim-features-shared-test-cases oa-sim-feature-lists oa-sim-occupancy-shared oa-test-support)
  add_test(NAME sim-features-shared-placement COMMAND oa-sim-features-shared-test)

  add_executable(oa-sim-features-shared-burning-test tests/burning_test.cpp)
  target_link_libraries(oa-sim-features-shared-burning-test PRIVATE oa-sim-features-shared
    oa-sim-features-shared-test-cases oa-sim-feature-lists oa-sim-occupancy-shared oa-test-support)
  add_test(NAME sim-features-shared-burning COMMAND oa-sim-features-shared-burning-test)
endif()
