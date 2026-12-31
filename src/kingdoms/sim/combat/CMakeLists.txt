# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms combat announcements and shots.
# The hit record type and the two kind numbers are published here.
# Shots are claimed, fired and stepped here, so the library links the map and
# the shared fixed-point math those steps call.
oa_add_module_library(oa-kingdoms-sim-combat src/announcements.cpp src/shots.cpp
  src/trails.cpp src/flight.cpp src/pulses.cpp src/hits.cpp
  src/slots.cpp src/shot_walk.cpp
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
    oa::data::match_rules
  PRIVATE
    oa::sim::projectiles_shared
    oa::sim::unit_events
    oa::base::rand15
    oa-options)
# A map feature reaches core removal through combat. Removal reaches scripts,
# which use the core cache and unit setup, including combat slot initialization.
set_property(TARGET oa-kingdoms-sim-combat PROPERTY LINK_INTERFACE_MULTIPLICITY 4)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-combat-aim tests/aim_test.cpp
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-combat tests/announcements_test.cpp
    PRIVATE oa-kingdoms-sim-combat oa-kingdoms-sim-health oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-combat-shots tests/shots_test.cpp
    PRIVATE oa-kingdoms-sim-combat oa::kingdoms::sim::core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-combat-trails tests/trails_test.cpp
    PRIVATE oa-kingdoms-sim-combat oa::kingdoms::sim::core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-combat-flight tests/flight_test.cpp
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-combat-pulses tests/pulses_test.cpp
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-combat-hits tests/hits_test.cpp
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-combat-slots tests/slots_test.cpp
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-combat-shot-walk tests/shot_walk_test.cpp
    PRIVATE oa-kingdoms-sim-combat oa-test-support oa-options)
endif()
