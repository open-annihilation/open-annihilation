# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit scripts. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-script src/script.cpp)
add_library(oa::kingdoms::sim::script ALIAS oa-kingdoms-sim-script)
target_include_directories(oa-kingdoms-sim-script PUBLIC include)
target_link_libraries(oa-kingdoms-sim-script PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-script PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-script-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-script-test PRIVATE oa-kingdoms-sim-script oa-test-support oa-options)
  add_test(NAME kingdoms-sim-script COMMAND oa-kingdoms-sim-script-test)
endif()
