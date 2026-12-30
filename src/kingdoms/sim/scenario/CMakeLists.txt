# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms mission and skirmish rules. The map script, its triggers and the
# mission commands have bodies. The victory checks share the mission rules.
oa_add_module_library(oa-kingdoms-sim-scenario
  src/mission_files.cpp
  src/map_script.cpp
  src/victory.cpp
  src/mission_state.cpp
  src/mission_end.cpp
  src/scenario_script.cpp
  src/mission_units.cpp
  src/scenario_rules.cpp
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
    oa::sim::victory
  PRIVATE
    oa::sim::particle_steps
    oa::base::bytes
    oa::base::text
    oa::kingdoms::sim::health
    oa::base::game_math
    oa::data::mission_bind
    oa::data::mission_table
    oa::formats::tdf
    oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-scenario tests/mission_files_test.cpp
    tests/map_script_test.cpp tests/victory_test.cpp
    PRIVATE
      oa-kingdoms-sim-scenario
      oa::base::rand15
      oa::data::mission_bind
      oa::formats::tdf
      oa::sim::victory
      oa-test-support
      oa-options)
  oa_add_module_test(kingdoms-sim-scenario-state tests/mission_state_test.cpp
    PRIVATE oa-kingdoms-sim-scenario oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-scenario-end tests/mission_end_test.cpp
    PRIVATE oa-kingdoms-sim-scenario oa::base::text oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-scenario-placements tests/scenario_script_test.cpp
    PRIVATE oa-kingdoms-sim-scenario oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-scenario-units tests/mission_units_test.cpp
    PRIVATE oa-kingdoms-sim-scenario oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-scenario-rules tests/scenario_rules_test.cpp
    PRIVATE oa-kingdoms-sim-scenario oa-test-support oa-options)
endif()
