# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms combat. Three routines are named here and have no body yet.
# The hit record type and the two kind numbers are published here.
# Shots are claimed, fired and stepped here, so the library links the map and
# the shared fixed-point math those steps call.
add_library(oa-kingdoms-sim-combat src/sim-combat-01.cpp src/sim-combat-02.cpp)
add_library(oa::kingdoms::sim::combat ALIAS oa-kingdoms-sim-combat)
target_include_directories(oa-kingdoms-sim-combat PUBLIC include)
target_link_libraries(oa-kingdoms-sim-combat
  PUBLIC
    oa::kingdoms::core::combat
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::sim::map
    oa::kingdoms::sim::orders
    oa::base::game_math
  PRIVATE
    oa::base::rand15
    oa-options)
target_compile_features(oa-kingdoms-sim-combat PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-combat-test tests/sim-combat-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-test
    PRIVATE
      oa-kingdoms-sim-combat
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-combat COMMAND oa-kingdoms-sim-combat-test)

  add_executable(oa-kingdoms-sim-combat-shots-test tests/sim-combat-02_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-shots-test
    PRIVATE
      oa-kingdoms-sim-combat
      oa::kingdoms::sim::core
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-combat-shots COMMAND oa-kingdoms-sim-combat-shots-test)
endif()
