# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms spells. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-spells src/spells.cpp)
add_library(oa::kingdoms::sim::spells ALIAS oa-kingdoms-sim-spells)
target_include_directories(oa-kingdoms-sim-spells PUBLIC include)
target_link_libraries(oa-kingdoms-sim-spells PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-spells PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-spells-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-spells-test PRIVATE oa-kingdoms-sim-spells oa-test-support oa-options)
  add_test(NAME kingdoms-sim-spells COMMAND oa-kingdoms-sim-spells-test)
endif()
