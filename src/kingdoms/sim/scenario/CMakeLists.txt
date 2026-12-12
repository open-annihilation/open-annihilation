# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms mission and skirmish rules. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-scenario src/scenario.cpp)
add_library(oa::kingdoms::sim::scenario ALIAS oa-kingdoms-sim-scenario)
target_include_directories(oa-kingdoms-sim-scenario PUBLIC include)
target_link_libraries(oa-kingdoms-sim-scenario PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-scenario PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-scenario-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-scenario-test PRIVATE oa-kingdoms-sim-scenario oa-test-support oa-options)
  add_test(NAME kingdoms-sim-scenario COMMAND oa-kingdoms-sim-scenario-test)
endif()
