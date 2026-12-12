# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms combat records shared by the simulation. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-core-combat src/combat.cpp)
add_library(oa::kingdoms::core::combat ALIAS oa-kingdoms-core-combat)
target_include_directories(oa-kingdoms-core-combat PUBLIC include)
target_link_libraries(oa-kingdoms-core-combat PRIVATE oa-options)
target_compile_features(oa-kingdoms-core-combat PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-core-combat-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-core-combat-test PRIVATE oa-kingdoms-core-combat oa-test-support oa-options)
  add_test(NAME kingdoms-core-combat COMMAND oa-kingdoms-core-combat-test)
endif()
