# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms map features in the battle. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-features src/features.cpp)
add_library(oa::kingdoms::sim::features ALIAS oa-kingdoms-sim-features)
target_include_directories(oa-kingdoms-sim-features PUBLIC include)
target_link_libraries(oa-kingdoms-sim-features PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-features PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-features-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-features-test PRIVATE oa-kingdoms-sim-features oa-test-support oa-options)
  add_test(NAME kingdoms-sim-features COMMAND oa-kingdoms-sim-features-test)
endif()
