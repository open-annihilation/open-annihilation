# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms combat announcements and shots.
# The hit record type and the two kind numbers are published here.
# Shots are claimed, fired and stepped here, so the library links the map and
# the shared fixed-point math those steps call.
add_library(oa-kingdoms-sim-combat src/sim-combat-01.cpp src/sim-combat-02.cpp)
target_sources(oa-kingdoms-sim-combat PRIVATE src/sim-combat-03.cpp src/sim-combat-04.cpp)
target_sources(oa-kingdoms-sim-combat PRIVATE src/sim-combat-05.cpp)
target_sources(oa-kingdoms-sim-combat PRIVATE src/sim-combat-06.cpp)
target_sources(oa-kingdoms-sim-combat PRIVATE src/slots.cpp src/shot_walk.cpp)
add_library(oa::kingdoms::sim::combat ALIAS oa-kingdoms-sim-combat)
# A map feature reaches core removal through combat. Removal reaches scripts,
# which use the core cache and unit setup, including combat slot initialization.
set_property(TARGET oa-kingdoms-sim-combat PROPERTY LINK_INTERFACE_MULTIPLICITY 4)
target_include_directories(oa-kingdoms-sim-combat PUBLIC include)
target_link_libraries(oa-kingdoms-sim-combat
  PUBLIC
    oa::kingdoms::core::combat
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::sim::map
    oa::kingdoms::sim::core
    oa::kingdoms::sim::script
    oa::kingdoms::sim::orders
    oa::kingdoms::data::defs_effects
    oa::kingdoms::data::defs_units
    oa::base::geometry
    oa::base::game_math
  PRIVATE
    oa::sim::projectiles_shared
    oa::sim::unit_events
    oa::base::rand15
    oa-options)
target_compile_features(oa-kingdoms-sim-combat PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-combat-aim-test tests/aim_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-aim-test
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  add_test(NAME kingdoms-sim-combat-aim COMMAND oa-kingdoms-sim-combat-aim-test)

  add_executable(oa-kingdoms-sim-combat-test tests/sim-combat-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-test
    PRIVATE
      oa-kingdoms-sim-combat
      oa-kingdoms-sim-health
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

  add_executable(oa-kingdoms-sim-combat-trails-test tests/sim-combat-03_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-trails-test
    PRIVATE
      oa-kingdoms-sim-combat
      oa::kingdoms::sim::core
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-combat-trails COMMAND oa-kingdoms-sim-combat-trails-test)

  add_executable(oa-kingdoms-sim-combat-flight-test tests/sim-combat-04_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-flight-test
    PRIVATE
      oa-kingdoms-sim-combat
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-combat-flight COMMAND oa-kingdoms-sim-combat-flight-test)

  add_executable(oa-kingdoms-sim-combat-pulses-test tests/sim-combat-05_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-pulses-test
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  add_test(NAME kingdoms-sim-combat-pulses COMMAND oa-kingdoms-sim-combat-pulses-test)

  add_executable(oa-kingdoms-sim-combat-hits-test tests/sim-combat-06_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-hits-test
    PRIVATE
      oa-kingdoms-sim-combat
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-combat-hits COMMAND oa-kingdoms-sim-combat-hits-test)

  add_executable(oa-kingdoms-sim-combat-slots-test tests/slots_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-slots-test
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  add_test(NAME kingdoms-sim-combat-slots COMMAND oa-kingdoms-sim-combat-slots-test)

  add_executable(oa-kingdoms-sim-combat-shot-walk-test tests/shot_walk_test.cpp)
  target_link_libraries(oa-kingdoms-sim-combat-shot-walk-test
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  add_test(NAME kingdoms-sim-combat-shot-walk COMMAND oa-kingdoms-sim-combat-shot-walk-test)
endif()
