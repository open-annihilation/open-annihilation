# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The shared state of a Kingdoms battle.
add_library(oa-kingdoms-sim-core
  src/sim-core-01.cpp
  src/sim-core-02.cpp
  src/sim-core-03.cpp
  src/mission_init.cpp
  src/sim-core-05.cpp
  src/sim-core-08.cpp
  src/sim-core-11.cpp
  src/sim-core-12.cpp
  src/sim-core-13.cpp
  src/sim-core-15.cpp
  src/sim-core-17.cpp)
add_library(oa::kingdoms::sim::core ALIAS oa-kingdoms-sim-core)
# The effect record alone, so a map stamp can name its mark byte without
# linking this library back (this library links the map).
add_library(oa-kingdoms-sim-core-effect INTERFACE)
add_library(oa::kingdoms::sim::core_effect ALIAS oa-kingdoms-sim-core-effect)
target_include_directories(oa-kingdoms-sim-core-effect INTERFACE include)
target_link_libraries(oa-kingdoms-sim-core-effect INTERFACE oa-base-layout)
target_include_directories(oa-kingdoms-sim-core PUBLIC include)
target_link_libraries(oa-kingdoms-sim-core PRIVATE oa-options oa::base::game_loop oa::base::rand15 oa::kingdoms::sim::health oa::sim::match_records oa::sim::unit_slots_shared)
target_link_libraries(oa-kingdoms-sim-core
  PUBLIC
    oa::base::game_math
    oa::kingdoms::core::game
    oa::kingdoms::core::net
    oa::kingdoms::core::unit)
target_link_libraries(oa-kingdoms-sim-core
  PUBLIC
    oa::kingdoms::core::combat
    oa::kingdoms::sim::map)
target_link_libraries(oa-kingdoms-sim-core
  PUBLIC
    oa::kingdoms::sim::movement
    oa::kingdoms::sim::script
    oa::kingdoms::sim::visibility)
target_link_libraries(oa-kingdoms-sim-core PRIVATE oa::kingdoms::sim::combat oa::data::mission_bind)
target_link_libraries(oa-kingdoms-sim-core PUBLIC oa::kingdoms::sim::orders)
target_link_libraries(oa-kingdoms-sim-core
  PUBLIC
    oa::kingdoms::data::defs_units
    oa::kingdoms::sim::scenario
    oa::kingdoms::sim::economy
    oa::kingdoms::sim::features_placement)
target_compile_features(oa-kingdoms-sim-core PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-core-test
    tests/sim-core-01_test.cpp
    tests/sim-core-02_test.cpp
    tests/sim-core-03_test.cpp)
  target_link_libraries(oa-kingdoms-sim-core-test
    PRIVATE oa-kingdoms-sim-core oa::base::game_math oa-test-support oa-options)
  target_link_libraries(oa-kingdoms-sim-core-test PRIVATE oa::kingdoms::sim::combat oa::data::mission_bind)
  target_link_libraries(oa-kingdoms-sim-core-test PRIVATE oa::sim::unit_events)
  target_link_libraries(oa-kingdoms-sim-core-test PRIVATE oa::base::geometry)
  target_link_libraries(oa-kingdoms-sim-core-test PRIVATE oa::kingdoms::present::view)
  add_test(NAME kingdoms-sim-core COMMAND oa-kingdoms-sim-core-test)

  add_executable(oa-kingdoms-sim-core-mission-test tests/mission_init_test.cpp)
  target_link_libraries(oa-kingdoms-sim-core-mission-test
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-core-mission COMMAND oa-kingdoms-sim-core-mission-test)

  add_executable(oa-kingdoms-sim-core-battle-test tests/sim-core-15_test.cpp)
  target_link_libraries(oa-kingdoms-sim-core-battle-test
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-core-battle COMMAND oa-kingdoms-sim-core-battle-test)

  add_executable(oa-kingdoms-sim-core-cache-test tests/sim-core-17_test.cpp)
  target_link_libraries(oa-kingdoms-sim-core-cache-test
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-core-cache COMMAND oa-kingdoms-sim-core-cache-test)

  add_executable(oa-kingdoms-sim-core-commands-test tests/sim-core-05_test.cpp)
  target_link_libraries(oa-kingdoms-sim-core-commands-test
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-core-commands COMMAND oa-kingdoms-sim-core-commands-test)

  add_executable(oa-kingdoms-sim-core-phases-test tests/sim-core-11_test.cpp)
  target_link_libraries(oa-kingdoms-sim-core-phases-test
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-core-phases COMMAND oa-kingdoms-sim-core-phases-test)

  add_executable(oa-kingdoms-sim-remote-test tests/sim-core-08_test.cpp)
  target_link_libraries(oa-kingdoms-sim-remote-test
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-remote COMMAND oa-kingdoms-sim-remote-test)

  add_executable(oa-kingdoms-sim-core-roster-test tests/sim-core-12_test.cpp)
  target_link_libraries(oa-kingdoms-sim-core-roster-test
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-core-roster COMMAND oa-kingdoms-sim-core-roster-test)

  add_executable(oa-kingdoms-sim-core-session-test tests/sim-core-13_test.cpp)
  target_link_libraries(oa-kingdoms-sim-core-session-test
    PRIVATE oa-kingdoms-sim-core oa-test-support oa-options)
  target_link_libraries(oa-kingdoms-sim-core-session-test PRIVATE oa::kingdoms::sim::combat)
  add_test(NAME kingdoms-sim-core-session COMMAND oa-kingdoms-sim-core-session-test)
endif()
