# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms map features in a battle. This library publishes the size of a
# feature-animation record, the link that ends a list, the three list heads,
# and the move of one record between those lists.
add_library(oa-kingdoms-sim-features
  src/features.cpp
  src/sim-features-01.cpp)
add_library(oa::kingdoms::sim::features ALIAS oa-kingdoms-sim-features)
target_include_directories(oa-kingdoms-sim-features PUBLIC include)
target_link_libraries(oa-kingdoms-sim-features
  PUBLIC oa::kingdoms::core::game
  PRIVATE oa::sim::feature_lists oa-options)
target_compile_features(oa-kingdoms-sim-features PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-features-test tests/sim-features-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-test
    PRIVATE oa-kingdoms-sim-features oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features COMMAND oa-kingdoms-sim-features-test)
endif()
