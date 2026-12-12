# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms combat. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-combat src/combat.cpp)
add_library(oa::kingdoms::sim::combat ALIAS oa-kingdoms-sim-combat)
target_include_directories(oa-kingdoms-sim-combat PUBLIC include)
target_link_libraries(oa-kingdoms-sim-combat PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-combat PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-combat-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-test PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  add_test(NAME kingdoms-sim-combat COMMAND oa-kingdoms-sim-combat-test)
endif()
