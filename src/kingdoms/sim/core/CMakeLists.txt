# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The shared state of a Kingdoms battle.
oa_add_module_library(oa-kingdoms-sim-core
  src/units.cpp
  src/walk.cpp
  src/tick.cpp
  src/mission_init.cpp
  src/commands.cpp
  src/remote.cpp
  src/phases.cpp
  src/pool.cpp
  src/session.cpp
  src/vector_turns.cpp
  src/cache.cpp
  PUBLIC
    oa::base::game_math
    oa::data::match_rules
    oa::kingdoms::core::game
    oa::kingdoms::core::net
    oa::kingdoms::core::unit
    oa::sim::match_records
    oa::kingdoms::core::combat
    oa::kingdoms::sim::map
    oa::kingdoms::sim::movement
    oa::kingdoms::sim::script
    oa::kingdoms::sim::visibility
    oa::kingdoms::sim::orders
    oa::kingdoms::data::defs_units
    oa::kingdoms::sim::scenario
    oa::kingdoms::sim::economy
    oa::kingdoms::sim::features_placement
  PRIVATE
    oa-options
    oa::base::game_loop
    oa::base::rand15
    oa::kingdoms::sim::health
    oa::sim::unit_slots_shared
    oa::kingdoms::sim::combat
    oa::data::mission_bind)
# The effect record alone, so a map stamp can name its mark byte without
# linking this library back (this library links the map).
add_library(oa-kingdoms-sim-core-effect INTERFACE)
add_library(oa::kingdoms::sim::core_effect ALIAS oa-kingdoms-sim-core-effect)
target_include_directories(oa-kingdoms-sim-core-effect INTERFACE include)
target_link_libraries(oa-kingdoms-sim-core-effect INTERFACE oa-base-layout)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-core tests/units_test.cpp tests/walk_test.cpp
    tests/tick_test.cpp
    PRIVATE oa-kingdoms-sim-core oa::base::game_math oa-test-support oa-options
      oa::kingdoms::sim::combat oa::data::mission_bind oa::sim::unit_events oa::base::geometry
      oa::kingdoms::present::view)
  oa_add_module_test(kingdoms-sim-core-mission tests/mission_init_test.cpp
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-core-battle tests/vector_turns_test.cpp
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-core-cache tests/cache_test.cpp
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-core-commands tests/commands_test.cpp
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-core-phases tests/phases_test.cpp
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-remote tests/remote_test.cpp
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-core-roster tests/pool_test.cpp
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-core-session tests/session_test.cpp
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options oa::kingdoms::sim::combat)
endif()
