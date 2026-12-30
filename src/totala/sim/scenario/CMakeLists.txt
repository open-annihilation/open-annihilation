# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_scenario LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-scenario src/state.cpp src/outcome.cpp src/commander_rules.cpp
  src/conditions.cpp src/condition_persist.cpp
  PUBLIC oa-core-types oa-sim-simulation-state oa-data-defs oa-data-campaign oa-data-persist
    oa-sim-victory)
if(TARGET oa-options)
 target_link_libraries(oa-sim-scenario PUBLIC oa-options)
endif()
if(BUILD_TESTING)
 oa_add_module_test(scenario-state tests/state_test.cpp PRIVATE oa-sim-scenario)
 oa_add_module_test(scenario-outcome tests/outcome_test.cpp PRIVATE oa-sim-scenario)
 oa_add_module_test(scenario-commander-rules tests/commander_rules_test.cpp PRIVATE oa-sim-scenario)
 oa_add_module_test(scenario-timer tests/timer_test.cpp PRIVATE oa-sim-scenario)
 oa_add_module_test(scenario-pass tests/pass_test.cpp PRIVATE oa-sim-scenario)
 oa_add_module_test(scenario-campaign-conditions tests/campaign_conditions_test.cpp
   PRIVATE oa-sim-scenario)
 oa_add_module_test(scenario-conditions tests/conditions_test.cpp
   PRIVATE oa-base-text oa-sim-scenario)

 # The savegame accounts of the 18 condition kinds, pinned for every platform.
 oa_add_module_test(scenario-condition-accounts tests/condition_accounts_test.cpp
   PRIVATE oa-sim-scenario)
endif()
