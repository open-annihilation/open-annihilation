# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms mission and skirmish rules. The map script, its triggers and the
# mission commands have bodies. The victory checks share the mission rules.
add_library(oa-kingdoms-sim-scenario
  src/sim-mission-01.cpp
  src/sim-mission-02.cpp
  src/sim-mission-03.cpp
  src/sim-mission-04.cpp
  src/sim-mission-05.cpp
  src/sim-mission-07.cpp
  src/sim-mission-08.cpp
  src/scenario_rules.cpp)
add_library(oa::kingdoms::sim::scenario ALIAS oa-kingdoms-sim-scenario)
target_include_directories(oa-kingdoms-sim-scenario PUBLIC include)
target_link_libraries(oa-kingdoms-sim-scenario
  PUBLIC
    oa::base::rand15
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::data::save_bank
    oa::kingdoms::sim::ai
    oa::kingdoms::sim::combat
    oa::kingdoms::sim::core
    oa::kingdoms::sim::map
    oa::kingdoms::sim::orders
    oa::kingdoms::sim::script
    oa::kingdoms::sim::visibility
  PRIVATE
    oa::sim::particle_steps
    oa::base::bytes
    oa::base::text
    oa::kingdoms::sim::health
    oa::base::game_math
    oa::data::mission_bind
    oa::data::mission_table
    oa::formats::tdf
    oa::sim::victory
    oa-options)
target_compile_features(oa-kingdoms-sim-scenario PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-scenario-test
    tests/sim-mission-01_test.cpp
    tests/sim-mission-02_test.cpp
    tests/sim-mission-03_test.cpp)
  target_link_libraries(oa-kingdoms-sim-scenario-test
    PRIVATE
      oa-kingdoms-sim-scenario
      oa::base::rand15
      oa::data::mission_bind
      oa::formats::tdf
      oa::sim::victory
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-scenario COMMAND oa-kingdoms-sim-scenario-test)
  add_executable(oa-kingdoms-sim-scenario-state-test tests/sim-mission-04_test.cpp)
  target_link_libraries(oa-kingdoms-sim-scenario-state-test
    PRIVATE oa-kingdoms-sim-scenario oa-test-support oa-options)
  add_test(NAME kingdoms-sim-scenario-state COMMAND oa-kingdoms-sim-scenario-state-test)

  add_executable(oa-kingdoms-sim-scenario-end-test tests/sim-mission-05_test.cpp)
  target_link_libraries(oa-kingdoms-sim-scenario-end-test
    PRIVATE oa-kingdoms-sim-scenario oa::base::text oa-test-support oa-options)
  add_test(NAME kingdoms-sim-scenario-end COMMAND oa-kingdoms-sim-scenario-end-test)

  add_executable(oa-kingdoms-sim-scenario-placements-test tests/sim-mission-07_test.cpp)
  target_link_libraries(oa-kingdoms-sim-scenario-placements-test
    PRIVATE oa-kingdoms-sim-scenario oa-test-support oa-options)
  add_test(NAME kingdoms-sim-scenario-placements COMMAND oa-kingdoms-sim-scenario-placements-test)

  add_executable(oa-kingdoms-sim-scenario-units-test tests/sim-mission-08_test.cpp)
  target_link_libraries(oa-kingdoms-sim-scenario-units-test
    PRIVATE oa-kingdoms-sim-scenario oa-test-support oa-options)
  add_test(NAME kingdoms-sim-scenario-units COMMAND oa-kingdoms-sim-scenario-units-test)

  add_executable(oa-kingdoms-sim-scenario-rules-test tests/scenario_rules_test.cpp)
  target_link_libraries(oa-kingdoms-sim-scenario-rules-test
    PRIVATE oa-kingdoms-sim-scenario oa-test-support oa-options)
  add_test(NAME kingdoms-sim-scenario-rules COMMAND oa-kingdoms-sim-scenario-rules-test)
endif()
