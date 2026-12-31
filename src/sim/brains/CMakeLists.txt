# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A computer seat played by a sandboxed Lua brain: the package is loaded,
# fits and start run, and the match calls the seat's hooks instead of the
# built-in order tick.

# The Classic fingerprint is computed at build time. A missing or empty
# brains/classic folder writes an empty value, and then no package is Classic.
set(oa_brains_generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(oa_classic_fingerprint_header "${oa_brains_generated}/classic_fingerprint.hpp")
set(oa_classic_sample_header "${oa_brains_generated}/classic_sample_fingerprint.hpp")
file(GLOB_RECURSE oa_classic_tree CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/brains/classic/*")
file(GLOB_RECURSE oa_classic_sample_tree CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/classic-sample/*")
add_custom_command(
  OUTPUT "${oa_classic_fingerprint_header}"
  COMMAND "${CMAKE_COMMAND}" -D "SOURCE_DIR=${PROJECT_SOURCE_DIR}/brains/classic"
          -D "OUTPUT=${oa_classic_fingerprint_header}" -D CONSTANT=classic_fingerprint_builtin
          -P "${CMAKE_CURRENT_SOURCE_DIR}/classic_fingerprint.cmake"
  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/classic_fingerprint.cmake" ${oa_classic_tree}
  VERBATIM)
add_custom_command(
  OUTPUT "${oa_classic_sample_header}"
  COMMAND "${CMAKE_COMMAND}" -D "SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/classic-sample"
          -D "OUTPUT=${oa_classic_sample_header}" -D CONSTANT=classic_sample_fingerprint
          -P "${CMAKE_CURRENT_SOURCE_DIR}/classic_fingerprint.cmake"
  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/classic_fingerprint.cmake" ${oa_classic_sample_tree}
  VERBATIM)

add_library(oa-sim-brains
  src/check.cpp
  src/classic.cpp
  src/definitions.cpp
  src/handles.cpp
  src/lua_chat.cpp
  src/lua_counts.cpp
  src/lua_debug.cpp
  src/lua_defs.cpp
  src/lua_game.cpp
  src/lua_library.cpp
  src/lua_map.cpp
  src/lua_me.cpp
  src/lua_networks.cpp
  src/lua_orders.cpp
  src/lua_profile.cpp
  src/lua_record.cpp
  src/lua_sight.cpp
  src/profile.cpp
  src/random.cpp
  src/read_only.cpp
  src/save.cpp
  src/seat.cpp
  src/seat_hooks.cpp
  src/seat_log.cpp
  src/shadow.cpp
  src/timers.cpp
  "${oa_classic_fingerprint_header}")
add_library(oa::sim::brains ALIAS oa-sim-brains)
target_include_directories(oa-sim-brains PUBLIC include PRIVATE "${oa_brains_generated}")
target_compile_features(oa-sim-brains PUBLIC cxx_std_20)
target_link_libraries(oa-sim-brains
  PUBLIC oa-base-layout oa-base-sha256 oa-data-script-host oa-data-brain-facts
  PRIVATE oa-data-profile-lines oa-data-limits oa-base-game-math oa-base-sha256 oa-data-neural
    oa-formats-oann oa-options oa-data-field-schema)

if(BUILD_TESTING)
  oa_add_module_test(sim-brains-seat tests/seat_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-formats-oann oa-test-match
      oa-options)
  set_tests_properties(sim-brains-seat PROPERTIES TIMEOUT 120)

  # The facts a brain reads, the read-only game table and a load check with
  # no match. The made-up brain is fact-reader.
  oa_add_module_test(sim-brains-game tests/game_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options)
  target_compile_definitions(oa-sim-brains-game-test PRIVATE
    OA_FACT_READER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/fact-reader")
  set_tests_properties(sim-brains-game PROPERTIES TIMEOUT 120)

  oa_add_module_test(sim-brains-me tests/me_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash)
  target_include_directories(oa-sim-brains-me-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_compile_definitions(
    oa-sim-brains-me-test PRIVATE
    "OA_SIDE_READER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data/side-reader\"")
  set_tests_properties(sim-brains-me PROPERTIES TIMEOUT 180)

  # What a brain reads of its seat's economy: produced, requested and spent,
  # building from a full store, from an empty one, and idle. The made-up
  # brain is economy-reader.
  oa_add_module_test(sim-brains-economy tests/economy_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options)
  target_compile_definitions(
    oa-sim-brains-economy-test PRIVATE
    "OA_ECONOMY_READER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data/economy-reader\"")
  set_tests_properties(sim-brains-economy PROPERTIES TIMEOUT 120)

  oa_add_module_test(sim-brains-events tests/events_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash)
  set_tests_properties(sim-brains-events PROPERTIES TIMEOUT 180)

  # What a seat may see, and the search a full-awareness brain may run.
  # The made-up brains are fog-reader and full-sight.
  oa_add_module_test(sim-brains-sight tests/sight_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash)
  target_include_directories(oa-sim-brains-sight-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_compile_definitions(
    oa-sim-brains-sight-test PRIVATE
    "OA_FOG_READER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data/fog-reader\""
    "OA_FULL_SIGHT_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data/full-sight\"")
  set_tests_properties(sim-brains-sight PROPERTIES TIMEOUT 180)

  # The seat's own units counted by name and by tag, and the match's unit
  # limit, with Enhanced Mode Off and under Revision 1.
  oa_add_module_test(sim-brains-counts tests/counts_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-data-enhanced-mode oa-sim-state-hash)
  target_include_directories(oa-sim-brains-counts-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  set_tests_properties(sim-brains-counts PROPERTIES TIMEOUT 180)

  # Unit, weapon and feature records. The made-up brain is definition-reader.
  # --data compares every installed unit with the value the match loaded.
  oa_add_module_test(sim-brains-defs tests/defs_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-base-game-math oa-test-match
      oa-options oa-data-field-schema oa-data-mission-types oa-data-unit-definitions oa-data-defs
      oa-data-defs-assets oa-formats-hpi oa-test-game-data)
  target_include_directories(oa-sim-brains-defs-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_compile_definitions(
    oa-sim-brains-defs-test PRIVATE
    "OA_DEFINITION_READER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data/definition-reader\"")
  set_tests_properties(sim-brains-defs PROPERTIES TIMEOUT 120)
  oa_add_game_data_test(sim-brains-defs-data oa-sim-brains-defs-test --data)

  oa_add_module_test(sim-brains-random tests/random_test.cpp "${oa_classic_fingerprint_header}"
    "${oa_classic_sample_header}"
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options)
  target_include_directories(oa-sim-brains-random-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${oa_brains_generated}")
  target_compile_definitions(oa-sim-brains-random-test PRIVATE
    "OA_CLASSIC_DIR=\"${PROJECT_SOURCE_DIR}/brains/classic\""
    "OA_CLASSIC_SAMPLE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/classic-sample\"")
  set_tests_properties(sim-brains-random PROPERTIES TIMEOUT 60)

  oa_add_module_test(sim-brains-timers tests/timers_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options)
  set_tests_properties(sim-brains-timers PROPERTIES TIMEOUT 60)

  oa_add_module_test(sim-brains-logs tests/logs_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash)
  set_tests_properties(sim-brains-logs PROPERTIES TIMEOUT 120)

  oa_add_module_test(sim-brains-chat tests/chat_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash)
  target_compile_definitions(
    oa-sim-brains-chat-test PRIVATE
    "OA_CHAT_LISTENER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data/chat-listener\"")
  set_tests_properties(sim-brains-chat PROPERTIES TIMEOUT 120)

  # A failed turn hands the seat back. The made-up brain is steady-commander.
  oa_add_module_test(sim-brains-failure tests/failure_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options)
  set_tests_properties(sim-brains-failure PROPERTIES TIMEOUT 120)

  # AI profile lines, build lists and strategic strengths. The made-up brain
  # is profile-reader. --data checks every installed ai/*.txt profile.
  oa_add_module_test(sim-brains-profile tests/profile_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-data-defs oa-formats-hpi oa-test-game-data)
  target_include_directories(oa-sim-brains-profile-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_compile_definitions(
    oa-sim-brains-profile-test PRIVATE
    "OA_PROFILE_READER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data/profile-reader\"")
  set_tests_properties(sim-brains-profile PROPERTIES TIMEOUT 120)
  oa_add_game_data_test(sim-brains-profile-data oa-sim-brains-profile-test --data)

  # The match map and movement regions. The made-up brain is map-reader.
  # No installed-map fixture exists, so there is no --data twin.
  oa_add_module_test(sim-brains-map tests/map_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash)
  target_include_directories(oa-sim-brains-map-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_compile_definitions(
    oa-sim-brains-map-test PRIVATE
    "OA_MAP_READER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data/map-reader\"")
  set_tests_properties(sim-brains-map PROPERTIES TIMEOUT 180)

  # The terrain calls of game.map against the match's own sight, reach and
  # digest. The made-up brain is terrain-reader.
  oa_add_module_test(sim-brains-terrain tests/terrain_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash)
  target_include_directories(oa-sim-brains-terrain-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  set_tests_properties(sim-brains-terrain PROPERTIES TIMEOUT 180)

  # Orders a seated brain gives, beside the same calls from C++. The made-up
  # brain is order-giver.
  oa_add_module_test(sim-brains-orders tests/orders_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash oa-sim-gameplay-input oa-data-mission-types)
  target_include_directories(oa-sim-brains-orders-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_compile_definitions(
    oa-sim-brains-orders-test PRIVATE
    "OA_ORDER_GIVER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data/order-giver\"")
  set_tests_properties(sim-brains-orders PROPERTIES TIMEOUT 180)

  # An order log of one move, one attack and one build from a seated brain,
  # and one move from a built-in seat. The made-up brain is order-log.
  oa_add_module_test(sim-brains-order-log tests/order_log_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash oa-sim-gameplay-input oa-data-mission-types)
  target_include_directories(oa-sim-brains-order-log-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  set_tests_properties(sim-brains-order-log PROPERTIES TIMEOUT 180)

  # Building sites a seated brain judges, beside the match's own checks.
  oa_add_module_test(sim-brains-sites tests/sites_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options)
  set_tests_properties(sim-brains-sites PROPERTIES TIMEOUT 120)

  # Networks, tensors and map grids. The made-up brain is steady-commander
  # and the made-up mod is ridge. No installed-map fixture is read.
  oa_add_module_test(sim-brains-networks tests/networks_test.cpp
    PRIVATE oa-sim-match-brains oa-data-neural oa-formats-oann oa-base-sha256 oa-sim-unit-movement
      oa-test-match oa-options)
  target_include_directories(oa-sim-brains-networks-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  set_tests_properties(sim-brains-networks PROPERTIES TIMEOUT 60)

  # Unit sets as tensors. The made-up brain is steady-commander and the
  # made-up mod is ridge. No installed-map fixture is read.
  oa_add_module_test(sim-brains-unit-sets tests/unit_sets_test.cpp
    PRIVATE oa-sim-match-brains oa-data-neural oa-formats-oann oa-base-sha256 oa-sim-unit-movement
      oa-test-match oa-options)
  target_include_directories(oa-sim-brains-unit-sets-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  set_tests_properties(sim-brains-unit-sets PROPERTIES TIMEOUT 120)

  # The logging host, the recording squad view, and the comparison.
  oa_add_module_test(sim-brains-shadow tests/shadow_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options)
  set_tests_properties(sim-brains-shadow PROPERTIES TIMEOUT 120)

  # steady-shadow beside the built-in player for 1,200 ticks.
  oa_add_module_test(sim-brains-shadow-match tests/shadow_match_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash)
  target_compile_definitions(
    oa-sim-brains-shadow-match-test PRIVATE
    "OA_STEADY_SHADOW_DIR=\"${PROJECT_SOURCE_DIR}/tests/data/brains/steady-shadow\"")
  set_tests_properties(sim-brains-shadow-match PROPERTIES TIMEOUT 180)

  # A replay seat beside a recorded player: its orders are refused, the match is
  # unchanged, and it reads what a computer seat in that slot reads.
  oa_add_module_test(sim-brains-replay-seat tests/replay_seat_test.cpp
    PRIVATE oa-sim-match-brains oa-sim-unit-movement oa-base-sha256 oa-test-match oa-options
      oa-sim-state-hash)
  set_tests_properties(sim-brains-replay-seat PROPERTIES TIMEOUT 120)

  # Classic beside the built-in player on the computer-player fake.
  # --data checks the installed ai/default.txt profile.
  add_executable(oa-sim-brains-classic-test tests/classic_test.cpp tests/classic_profile.cpp)
  target_include_directories(oa-sim-brains-classic-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_libraries(oa-sim-brains-classic-test PRIVATE oa-sim-match-brains oa-sim-unit-movement
    oa-base-game-math oa-base-sha256 oa-test-match oa-options oa-data-unit-definitions
    oa-formats-hpi oa-test-game-data)
  add_test(NAME sim-brains-classic COMMAND oa-sim-brains-classic-test
    "${PROJECT_SOURCE_DIR}/brains/classic")
  set_tests_properties(sim-brains-classic PROPERTIES TIMEOUT 180)
  oa_add_game_data_test(sim-brains-classic-data oa-sim-brains-classic-test --data
    "${PROJECT_SOURCE_DIR}/brains/classic")
  set_tests_properties(sim-brains-classic-data PROPERTIES TIMEOUT 180)

  # The match-level build cases, once by the built-in player and once with
  # Classic. About twenty pairs of 1,200 ticks: five cases, three rule sets
  # with the modded set played twice, and each ai.* hack on its own.
  add_executable(oa-sim-brains-classic-match-test tests/classic_match_test.cpp)
  target_include_directories(
    oa-sim-brains-classic-match-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_libraries(oa-sim-brains-classic-match-test PRIVATE oa-sim-match-brains oa-sim-unit-movement
    oa-base-game-math oa-base-sha256 oa-test-match oa-options oa-data-unit-definitions
    oa-formats-hpi oa-test-game-data oa-sim-state-hash)
  add_test(NAME sim-brains-classic-match COMMAND oa-sim-brains-classic-match-test
    "${PROJECT_SOURCE_DIR}/brains/classic")
  set_tests_properties(sim-brains-classic-match PROPERTIES TIMEOUT 600)

  # Orders a game plays itself, and the unit fields a seat reads with no match.
  oa_add_module_test(sim-brains-played tests/played_test.cpp
    PRIVATE oa-sim-match-brains oa-test-support oa-options)
  target_include_directories(
    oa-sim-brains-played-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  set_tests_properties(sim-brains-played PROPERTIES TIMEOUT 60)

  # The calls a game adds, and the package that has Classic's calls there.
  oa_add_module_test(sim-brains-library tests/library_test.cpp
    PRIVATE oa-sim-match-brains oa-base-game-math oa-test-support)
  set_tests_properties(sim-brains-library PROPERTIES TIMEOUT 60)
endif()
