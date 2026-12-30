# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_combat_state LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-combat-state src/combat_state.cpp
  PUBLIC oa-sim-ballistics oa-base-game-math oa-core-types oa-data-defs
  PRIVATE oa-sim-ai-shared)
if(TARGET oa-options)
  target_link_libraries(oa-sim-combat-state PUBLIC oa-options)
endif()
if(BUILD_TESTING)
  oa_add_module_test(combat-state tests/combat_state_test.cpp PRIVATE oa-sim-combat-state)
  # The installed game's weapons, loaded as a match loads them.
  oa_add_module_test(combat-state-installed-weapons tests/installed_weapons_test.cpp
    PRIVATE oa-sim-combat-state oa-data-defs-assets oa-formats-hpi oa-test-game-data)
  oa_game_data_tests(combat-state-installed-weapons)
endif()
