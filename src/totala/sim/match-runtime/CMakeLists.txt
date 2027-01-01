# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_match_runtime LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-match-runtime src/script.cpp src/unit.cpp src/spawn_bridge.cpp
  src/match.cpp src/tick.cpp src/tick_host.cpp src/tick_host_orders.cpp src/tick_host_attack.cpp
  src/tick_host_construction.cpp src/tick_host_health.cpp src/tick_host_weapons.cpp
  src/tick_host_movement.cpp src/tick_damage.cpp src/tick_projectiles.cpp src/tick_economy.cpp
  src/tick_construction.cpp src/tick_ai_builders.cpp src/tick_missions.cpp src/tick_orders.cpp
  src/order_log.cpp src/tick_missions_ground.cpp src/tick_missions_command.cpp
  src/tick_host_guard.cpp src/tick_missions_attack.cpp src/tick_missions_build.cpp src/tick_missions_vtol.cpp
  src/tick_missions_vtol_build.cpp src/tick_missions_air.cpp src/tick_missions_kickout.cpp
  src/tick_detection.cpp src/movement_maps.cpp src/targeting.cpp src/command.cpp
  src/construction_orders.cpp src/effects.cpp src/features.cpp src/saved_orders.cpp src/trace.cpp
  src/computer_host.cpp src/unit_rules.cpp src/metal_makers.cpp src/intel.cpp src/keyframe.cpp
  src/structure_gifts.cpp src/off_map_targets.cpp src/ai_retarget.cpp src/group_searches.cpp
  PUBLIC oa-sim-structure-gifts oa-sim-ai oa-sim-unit-spawn oa-formats-cob oa-sim-script-vm oa-sim-unit-script
    oa-sim-model-runtime oa-sim-unit-spawn-runtime oa-sim-unit-movement oa-sim-spatial-state
    oa-sim-visibility-state oa-sim-combat-state oa-base-game-math oa-sim-ground-orders
    oa-sim-unit-activation oa-sim-scenario oa-sim-unit-health oa-sim-weapon-execution
    oa-sim-world-environment oa-sim-detection oa-data-defs oa-sim-effect-particles
    oa-sim-feature-runtime oa-sim-map-runtime oa-sim-trace oa-data-mission-types
    oa-sim-gameplay-input oa-sim-air oa-data-persist oa-data-limits oa-data-match-rules
    oa-base-sha256 oa-base-threads oa-data-enhanced-mode oa-base-rand15 oa-sim-transport-groups
    oa-sim-rule-state oa-sim-factory-controls oa-sim-site-clearing
  PRIVATE oa-sim-unit-tests-shared oa-sim-unit-slots-shared oa-sim-features-shared
    oa-sim-unit-events oa-sim-piece-query oa-sim-ai-shared oa-sim-build-site oa-sim-order-scheduler
    oa-sim-selection oa-sim-sight oa-sim-occupancy-shared oa-sim-air-flight-shared
    oa-sim-projectiles-shared)
if(TARGET oa-options)
 target_link_libraries(oa-sim-match-runtime PUBLIC oa-options)
endif()
# The tests' way into single pieces of a match's tick, through its tick host
# (tests/support/match_tick_access.hpp), so that no test includes the
# match's private headers.
if(BUILD_TESTING)
 add_library(oa-sim-match-runtime-tick-access STATIC src/match_tick_access.cpp)
 add_library(oa::sim::match_runtime_tick_access ALIAS oa-sim-match-runtime-tick-access)
 target_include_directories(oa-sim-match-runtime-tick-access PUBLIC tests/support)
 target_link_libraries(oa-sim-match-runtime-tick-access PUBLIC oa-sim-match-runtime PRIVATE oa-sim-build-site oa-sim-order-scheduler oa-sim-air-flight-shared)
 # The battles the match's own tests play, for tests of what draws them
 # (tests/combat_fixture.hpp, tests/saved_game.hpp).
 add_library(oa-sim-match-runtime-test-battles INTERFACE)
 add_library(oa::sim::match_runtime_test_battles ALIAS oa-sim-match-runtime-test-battles)
 target_include_directories(oa-sim-match-runtime-test-battles INTERFACE tests)
 target_link_libraries(oa-sim-match-runtime-test-battles INTERFACE oa-sim-match-runtime)
endif()
add_library(oa-sim-match-runtime-mission-units src/mission_unit_binding.cpp)
add_library(oa::sim::match_runtime_mission_units ALIAS oa-sim-match-runtime-mission-units)
target_link_libraries(oa-sim-match-runtime-mission-units PUBLIC oa-sim-match-runtime oa-sim-mission-units PRIVATE oa-sim-gameplay-input oa-data-mission-types)
if(BUILD_TESTING)
 oa_add_module_test(match-mission-units tests/mission_units_test.cpp
   PRIVATE oa-sim-match-runtime-mission-units)
 oa_add_module_test(match-runtime tests/script_test.cpp PRIVATE oa-sim-match-runtime)
  oa_add_module_test(offline-match tests/offline_test.cpp PRIVATE oa-base-text oa-sim-match-runtime)
  oa_add_module_test(match-lcg tests/lcg_test.cpp PRIVATE oa-test-match oa-options)
  oa_add_module_test(match-economy tests/economy_test.cpp PRIVATE oa-sim-match-runtime)
  oa_add_module_test(match-economy-rules tests/economy_rules_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-command tests/command_test.cpp
   PRIVATE oa-sim-match-runtime oa-test-support)
 oa_add_module_test(match-attack-orders tests/attack_orders_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-construction-orders tests/construction_orders_test.cpp
   PRIVATE oa-sim-match-runtime oa-test-support)
 oa_add_module_test(match-build-grid tests/build_grid_test.cpp PRIVATE oa-test-match)
 oa_add_module_test(match-movement-maps tests/movement_maps_test.cpp
   PRIVATE oa-sim-match-runtime oa-data-enhanced-mode)
 oa_add_module_test(match-building-site tests/building_site_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-build-cursor tests/build_cursor_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-effect-hooks tests/effect_hooks_test.cpp
   PRIVATE oa-sim-match-runtime oa-sim-feature-runtime-test-cases)
 oa_add_module_test(match-weapon-tick tests/weapon_tick_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-combat-damage tests/combat_damage_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-target-observers tests/target_observers_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access)
 target_include_directories(oa-match-target-observers-test PRIVATE src)
 oa_add_module_test(match-saved-orders tests/saved_orders_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-saved-reload tests/saved_reload_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-sight-reset tests/sight_reset_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-sight-coverage tests/sight_coverage_test.cpp
   PRIVATE oa-sim-match-runtime oa-test-support)
 oa_add_module_test(match-intel tests/intel_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-keyframe tests/keyframe_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-seen-changes tests/seen_changes_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-player-contacts tests/player_contacts_test.cpp
   PRIVATE oa-sim-match-runtime oa-sim-state-hash)
 oa_add_module_test(match-commander-rule tests/commander_rule_test.cpp
   PRIVATE oa-base-text oa-sim-match-runtime)
 oa_add_module_test(match-commander-placement tests/commander_placement_test.cpp
   PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-weapon-rules tests/weapon_rules_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-mod-rules tests/mod_rules_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-dgun-order tests/dgun_order_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-observer-pulse tests/observer_pulse_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-death-paths tests/death_paths_test.cpp
   PRIVATE oa-base-text oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-veterancy-repair tests/veterancy_repair_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-shared-deaths tests/shared_deaths_test.cpp
   PRIVATE oa-base-text oa-sim-match-runtime)
 oa_add_module_test(match-shared-events tests/shared_events_test.cpp
   PRIVATE oa-base-text oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-carry-links tests/carry_links_test.cpp
   PRIVATE oa-sim-match-runtime oa-test-support oa-netgame-transport)
 oa_add_module_test(match-features tests/features_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-saved-features tests/saved_features_test.cpp
   PRIVATE oa-base-text oa-sim-match-runtime)
 oa_add_module_test(match-scenario-conditions tests/scenario_conditions_test.cpp
   PRIVATE oa-base-text oa-sim-match-runtime-mission-units)
 oa_add_module_test(match-missions-vtol-build tests/missions_vtol_build_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-missions-vtol tests/missions_vtol_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-aircraft-flight tests/aircraft_flight_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-missions-air tests/missions_air_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-campaign-orders tests/campaign_orders_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-missions-ground tests/missions_ground_test.cpp
   PRIVATE oa-base-text oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-missions-orders tests/missions_orders_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access)
 oa_add_module_test(match-order-rules tests/order_rules_test.cpp
   PRIVATE oa-base-text oa-sim-match-runtime-tick-access)

 oa_add_module_test(match-naval tests/naval_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access oa-formats-hpi oa-data-defs-assets oa-test-game-data)
 # The installed game's ships, submarines, amphibians and shipyard.
 oa_add_game_data_test(match-naval-data oa-match-naval-test --data)
 oa_add_module_test(match-feature-walls tests/feature_walls_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access oa-formats-hpi oa-data-defs-assets oa-test-game-data)
 # A finished wall leaves a feature; the installed dragon's teeth do too.
 oa_add_game_data_test(match-feature-walls-data oa-match-feature-walls-test --data)
 oa_add_module_test(match-attack-command tests/attack_command_test.cpp
   PRIVATE oa-sim-match-runtime oa-formats-hpi oa-data-defs-assets oa-test-game-data)
 oa_add_module_test(match-enhanced-strike-retarget tests/enhanced_strike_retarget_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access oa-data-enhanced-mode)
 oa_add_module_test(match-enhanced-attack-retention tests/enhanced_attack_retention_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access oa-data-enhanced-mode)
 oa_add_module_test(match-enhanced-rally-retention tests/enhanced_rally_retention_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access oa-data-enhanced-mode)
 # The installed game's kbots and vehicles, commanded on the move and from rest.
 oa_add_game_data_test(match-attack-command-data oa-match-attack-command-test --data)
 oa_add_module_test(match-transports tests/transports_test.cpp
   PRIVATE oa-sim-match-runtime oa-sim-gameplay-input oa-formats-hpi oa-data-defs-assets
     oa-test-game-data)
 # The same runs with the installed game's transport models and scripts.
 oa_add_game_data_test(match-transports-data oa-match-transports-test --data)
 oa_add_module_test(match-projectile-tick tests/projectile_tick_test.cpp
   PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-cloak tests/cloak_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-sight-memory tests/sight_memory_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-computer-build tests/computer_build_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-build-site-choice tests/build_site_choice_test.cpp
   PRIVATE oa-sim-match-runtime-mission-units)
 oa_add_module_test(match-seat-hooks tests/seat_hooks_test.cpp PRIVATE oa-sim-match-runtime)
 set_tests_properties(match-seat-hooks PROPERTIES TIMEOUT 120)
 oa_add_module_test(match-query-points tests/query_points_test.cpp PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-structure-orders tests/structure_orders_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access)

 add_executable(oa-match-trace-test tests/trace_test.cpp)
 target_link_libraries(oa-match-trace-test PRIVATE oa-sim-match-runtime)
 set(OA_MATCH_TRACE_STEM "${CMAKE_CURRENT_BINARY_DIR}/match-trace")
 add_test(NAME match-trace COMMAND oa-match-trace-test "${OA_MATCH_TRACE_STEM}")
 set_tests_properties(match-trace PROPERTIES FIXTURES_SETUP match-trace-streams)
 find_package(Python3 COMPONENTS Interpreter QUIET)
 if(Python3_FOUND)
   set(OA_TRACE_COMPARE "${open_annihilation_SOURCE_DIR}/tools/trace_compare.py")
   add_test(NAME match-trace-compare COMMAND ${Python3_EXECUTABLE} "${OA_TRACE_COMPARE}"
     "${OA_MATCH_TRACE_STEM}-a.trace" "${OA_MATCH_TRACE_STEM}-b.trace"
     --units "${OA_MATCH_TRACE_STEM}-a.units" "${OA_MATCH_TRACE_STEM}-b.units")
   add_test(NAME match-trace-compare-diverged COMMAND ${Python3_EXECUTABLE} "${OA_TRACE_COMPARE}"
     "${OA_MATCH_TRACE_STEM}-a.trace" "${OA_MATCH_TRACE_STEM}-c.trace"
     --units "${OA_MATCH_TRACE_STEM}-a.units" "${OA_MATCH_TRACE_STEM}-c.units")
   set_tests_properties(match-trace-compare match-trace-compare-diverged PROPERTIES FIXTURES_REQUIRED match-trace-streams)
   set_tests_properties(match-trace-compare-diverged PROPERTIES
     PASS_REGULAR_EXPRESSION "first difference at tick 11: unit fold.*slot [0-9]+: health [0-9]+ / [0-9]+")
 endif()

 # A synthetic skirmish's match-state and trace digests, pinned for every platform.
 oa_add_module_test(match-determinism tests/determinism_test.cpp
   PRIVATE oa-sim-state-hash oa-data-mod-profile)
 # A map of 2,040 attribute cells loads into a match, takes a move and
 # hashes the same on two runs.
 oa_add_module_test(match-large-map tests/large_map_test.cpp
   PRIVATE oa-sim-state-hash oa-formats-tnt oa-test-support)
 set_tests_properties(match-large-map PROPERTIES TIMEOUT 180)

 # The rules a match plays by and the state a rule keeps outside the records.
 oa_add_module_test(match-rules tests/rules_test.cpp PRIVATE oa-sim-state-hash)
 oa_add_module_test(match-enhanced-navigation-state tests/enhanced_navigation_state_test.cpp
   PRIVATE oa-sim-match-runtime oa-data-enhanced-mode)
 oa_add_module_test(match-crowd-counts tests/crowd_counts_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access oa-data-enhanced-mode)
 oa_add_module_test(match-group-searches tests/group_searches_test.cpp
   PRIVATE oa-sim-match-runtime oa-sim-state-hash oa-data-enhanced-mode)
 set_tests_properties(match-group-searches PROPERTIES TIMEOUT 600)
 oa_add_module_test(match-patrol-route-keep tests/patrol_route_keep_test.cpp
   PRIVATE oa-sim-match-runtime-tick-access oa-data-enhanced-mode)
 set_tests_properties(match-patrol-route-keep PROPERTIES TIMEOUT 120)
 oa_add_module_test(match-local-flow-terrain tests/local_flow_terrain_test.cpp
   PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-recovery-yield-gate tests/recovery_yield_gate_test.cpp
   PRIVATE oa-sim-match-runtime oa-sim-build-site oa-sim-order-scheduler oa-sim-air-flight-shared)
 target_include_directories(oa-match-recovery-yield-gate-test PRIVATE src)
 oa_add_module_test(match-enhanced-skips tests/enhanced_skips_test.cpp
   PRIVATE oa-sim-match-runtime oa-sim-state-hash oa-data-enhanced-mode)
 oa_add_module_test(match-live-route-corner tests/live_route_corner_test.cpp
   PRIVATE oa-sim-match-runtime)
 oa_add_module_test(match-live-route-corner-geometry tests/live_route_corner_geometry_test.cpp
   PRIVATE oa-sim-ground-orders oa-sim-unit-movement oa-test-support)
 target_include_directories(oa-match-live-route-corner-geometry-test PRIVATE src)
 oa_add_module_test(match-structure-gifts tests/structure_gifts_test.cpp
   PRIVATE oa-sim-match-runtime)

 # A mod's unit rules: slot reuse, sea occupy codes, building facings and build sites.
 oa_add_module_test(match-unit-rules tests/unit_rules_test.cpp PRIVATE oa-sim-match-runtime)

 # The shared random stream's draws, pinned for every platform.
 oa_add_module_test(match-shared-random tests/shared_random_test.cpp PRIVATE oa-sim-match-runtime)

 # The event hooks report every kind of event and change nothing the match computes.
 oa_add_module_test(match-event-hooks tests/event_hooks_test.cpp PRIVATE oa-sim-state-hash)

 oa_add_module_test(match-target-query tests/target_query_test.cpp
   PRIVATE oa-sim-combat-state oa-sim-spatial-state oa-test-support)
 target_include_directories(oa-match-target-query-test PRIVATE src)

 oa_add_module_test(match-static-passability-memo tests/static_passability_memo_test.cpp
   PRIVATE oa-sim-ground-orders oa-sim-spatial-state oa-test-support)
 target_include_directories(oa-match-static-passability-memo-test PRIVATE src)
 oa_add_module_test(match-route-prefix tests/route_prefix_test.cpp
   PRIVATE oa-sim-ground-orders oa-test-support)
 target_include_directories(oa-match-route-prefix-test PRIVATE src)

 # Every test program here may build its match on the shared fixture
 # (oa/test/match_services.hpp, oa/test/projectile_handle.hpp).
 # The three unit-script programs are added after this loop so they keep the
 # links they had, and are not given the match fixture.
 get_property(oa_match_runtime_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
 foreach(target IN LISTS oa_match_runtime_targets)
   get_target_property(target_type ${target} TYPE)
   if(target_type STREQUAL "EXECUTABLE")
     target_link_libraries(${target} PRIVATE oa-test-match)
   endif()
 endforeach()

 # Total Annihilation's unit-script calls: the shared routines with this
 # game's record, masks and mounted extensions.
 oa_add_module_test(unit-script tests/unit_script_test.cpp
   PRIVATE oa-sim-unit-script oa-sim-script-vm oa-core-types oa-formats-cob oa-data-match-rules
     oa-data-enhanced-mode oa-options)
 target_include_directories(oa-unit-script-test PRIVATE include)

 oa_add_module_test(unit-script-extensions tests/script_extensions_test.cpp
   PRIVATE oa-sim-unit-script oa-sim-script-vm oa-core-types oa-formats-cob oa-data-match-rules
     oa-data-enhanced-mode oa-test-support oa-options)
 target_include_directories(oa-unit-script-extensions-test PRIVATE include)

 # The extensions under an installed mod's own scripts: the game folder
 # OA_MOD_GAME_DIR names, with a mod installed over it, and the reference
 # profiles in OA_MOD_PROFILES_DIR. Skipped without them.
 oa_add_module_test(unit-script-extensions-mod-install tests/script_extensions_mod_test.cpp
   PRIVATE oa-sim-unit-script oa-sim-script-vm oa-core-types oa-formats-cob oa-data-match-rules
     oa-data-enhanced-mode oa-data-defs-assets oa-data-mod-profile oa-formats-hpi oa-platform-shims
     oa-test-support oa-options)
 target_include_directories(oa-unit-script-extensions-mod-install-test PRIVATE include)

 # The argument order of the match's unit-value read. The shared tests call
 # the template directly, so they never compile this translation unit.
 add_executable(oa-unit-script-arguments-test tests/unit_script_arguments_test.cpp)
 target_link_libraries(oa-unit-script-arguments-test PRIVATE oa-sim-match-runtime oa-test-support)
 add_test(NAME unit-script-argument-order COMMAND oa-unit-script-arguments-test)
 set_tests_properties(unit-script-extensions-mod-install PROPERTIES SKIP_RETURN_CODE 77)
 set(oa_mod_install_environment)
 if(DEFINED OA_MOD_GAME_DIR)
   list(APPEND oa_mod_install_environment "OA_MOD_GAME_DIR=${OA_MOD_GAME_DIR}")
 endif()
 if(DEFINED OA_MOD_PROFILES_DIR)
   list(APPEND oa_mod_install_environment "OA_MOD_PROFILES_DIR=${OA_MOD_PROFILES_DIR}")
 endif()
 if(oa_mod_install_environment)
   set_tests_properties(unit-script-extensions-mod-install PROPERTIES
     ENVIRONMENT "${oa_mod_install_environment}")
 endif()
endif()
