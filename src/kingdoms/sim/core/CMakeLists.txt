# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The shared state of a Kingdoms battle. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-core src/core.cpp)
add_library(oa::kingdoms::sim::core ALIAS oa-kingdoms-sim-core)
target_include_directories(oa-kingdoms-sim-core PUBLIC include)
target_link_libraries(oa-kingdoms-sim-core PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-core PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-core-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-core-test PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-core COMMAND oa-kingdoms-sim-core-test)
endif()
