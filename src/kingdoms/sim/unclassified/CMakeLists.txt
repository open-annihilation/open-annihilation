# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms simulation that has no group yet. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-unclassified src/unclassified.cpp)
add_library(oa::kingdoms::sim::unclassified ALIAS oa-kingdoms-sim-unclassified)
target_include_directories(oa-kingdoms-sim-unclassified PUBLIC include)
target_link_libraries(oa-kingdoms-sim-unclassified PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-unclassified PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-unclassified-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-unclassified-test PRIVATE oa-kingdoms-sim-unclassified oa-test-support oa-options)
  add_test(NAME kingdoms-sim-unclassified COMMAND oa-kingdoms-sim-unclassified-test)
endif()
