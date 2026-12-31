# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Network play's part of oa-game: its state for each runtime and the work it
# does on it (NetworkPlay, network_play.hpp, defined by the runtime_*.cpp
# sources here), the hooks of its extension table, the launch
# options and 3.1c game switches it takes, the checks that run the game
# networked, and the API an extension built on network play links
# (oa-app-netgame-sdk). The top-level CMakeLists.txt registers oa-app-netgame
# with oa_add_extension.

# The 3.1c command line's network switches, which write the launch block.
oa_add_module_library(oa-app-netgame-launch STATIC launch_switches.cpp
  PUBLIC oa-app-command-line oa-ui-frontend-multiplayer
  PRIVATE oa-base-text oa-options)

# The long options and 3.1c network switches, which the option test parses
# without a running app, and the launch files the system opens in the game.
add_library(oa-app-netgame-options STATIC net_options.cpp launch_file.cpp opened_launch.cpp)
add_library(oa::app::netgame_options ALIAS oa-app-netgame-options)
target_include_directories(oa-app-netgame-options PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(oa-app-netgame-options PUBLIC oa::app::headers oa-app-netgame-launch oa-netgame-frontend
  oa-app-command-line oa-ui-frontend-renderer oa-ui-frontend-state oa-sim-scenario oa-ui-screen-registry
  oa-core-types oa-session-demo
  PRIVATE oa-netgame oa-options oa-formats-oamod oa-formats-oamut oa-base-text oa-platform-shims oa-base-threads
  oa-platform-file-types oa-data-content-bundles oa-data-mutators)

# The lines a headless playback or a live headless match writes for its
# units and events, which their test checks without a running app.
add_library(oa-app-netgame-demo-export STATIC demo_export.cpp)
add_library(oa::app::netgame_demo_export ALIAS oa-app-netgame-demo-export)
target_include_directories(oa-app-netgame-demo-export PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(oa-app-netgame-demo-export PUBLIC oa-core-types oa-netgame oa-formats-oademo
  PRIVATE oa-base-text oa-platform-shims)

# The network rules a mod profile gives network play, which their test
# reads without a running app.
add_library(oa-app-netgame-wire-rules STATIC wire_rules_binding.cpp)
add_library(oa::app::netgame_wire_rules ALIAS oa-app-netgame-wire-rules)
target_include_directories(oa-app-netgame-wire-rules PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(oa-app-netgame-wire-rules PUBLIC oa-data-mod-profile oa-netgame)

# The recordings of games not yet finished: how a game is recorded, the files
# a recording keeps while it is made and the lock a game holds on them, and
# finishing the ones a crash left, which their test runs without a running
# app.
add_library(oa-app-netgame-recording-partials STATIC recording_partials.cpp)
add_library(oa::app::netgame_recording_partials ALIAS oa-app-netgame-recording-partials)
target_include_directories(oa-app-netgame-recording-partials PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(oa-app-netgame-recording-partials
  PUBLIC oa-app-package-install oa-formats-oademo oa-session-demo
  PRIVATE oa-app-shell-user-folder oa-app-headers oa-data-saves oa-platform-shims oa-options)

# The traffic readouts drawn over the battlefield through the engine's match
# overlay, which their test draws without a running app.
add_library(oa-app-netgame-traffic-overlay STATIC traffic_overlay.cpp)
add_library(oa::app::netgame_traffic_overlay ALIAS oa-app-netgame-traffic-overlay)
target_include_directories(oa-app-netgame-traffic-overlay PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(oa-app-netgame-traffic-overlay PUBLIC oa::app::headers oa-netgame oa-core-types
  PRIVATE oa-netgame-match oa-ui-traffic-readout oa-ui-console oa-present-world-renderer)

# The handler a request to end the program runs, as the game keeps it
# installed through its application modes and matches, which its test runs
# without a running app.
add_library(oa-app-netgame-close-handlers STATIC close_handlers.cpp)
add_library(oa::app::netgame_close_handlers ALIAS oa-app-netgame-close-handlers)
target_include_directories(oa-app-netgame-close-handlers PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(oa-app-netgame-close-handlers PUBLIC oa-core-types
  PRIVATE oa-ui-frontend-state oa-ui-frontend-multiplayer)

# The launch block as the running game binds it (where a launch lands,
# whether one is active, the multiplayer screens' link, the extension API's
# hooks) and the lines posted to a launched battle, which their test runs
# without a running app. It implements network play's API for the
# extensions built on it (oa/app/netgame/extension_api.hpp).
add_library(oa-app-netgame-launch-binding STATIC launch_binding.cpp battle_lines.cpp)
add_library(oa::app::netgame_launch_binding ALIAS oa-app-netgame-launch-binding)
target_include_directories(oa-app-netgame-launch-binding PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" include)
target_link_libraries(oa-app-netgame-launch-binding
  PUBLIC oa-app-netgame-close-handlers oa-app-netgame-launch oa-ui-frontend-multiplayer oa-core-types
    oa-netgame
  PRIVATE oa-base-text oa-formats-json)

# The sources that define NetworkPlay, Runtime's friend, and the hooks that reach it.
set(oa_app_netgame_sources
  runtime_console_network.cpp
  runtime_net.cpp
  runtime_demo.cpp
  runtime_replay_viewer.cpp
  extension.cpp
  runtime_netgame.cpp
  runtime_opened_launch.cpp
  runtime_report.cpp
  runtime_session_cheats.cpp)

# The recorder's report line names the engine's version.
set_property(SOURCE runtime_net.cpp APPEND
  PROPERTY COMPILE_DEFINITIONS "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
    "OA_ENGINE_VERSION_LABEL=\"${OA_VERSION_LABEL}\"")

if(TARGET oa-game)
  # multiplayer_menu_check.cpp, a self-check, drives the game through the
  # engine's check host and reaches no Runtime member.
  set(oa_app_netgame_check_sources "")
  if(OA_SELF_CHECKS)
    set(oa_app_netgame_check_sources multiplayer_menu_check.cpp)
  endif()
  add_library(oa-app-netgame STATIC ${oa_app_netgame_sources} ${oa_app_netgame_check_sources})
  add_library(oa::app::netgame ALIAS oa-app-netgame)
  target_include_directories(oa-app-netgame PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
  # The engine's extension SDK: its hooks, and the Runtime NetworkPlay
  # reaches, seen as oa-game's own sources see it (the engine applies an
  # extension's OA_RUNTIME_EXTENSION_MEMBERS to both).
  target_link_libraries(oa-app-netgame
    PUBLIC oa-app-netgame-options oa-app-netgame-traffic-overlay oa-app-netgame-close-handlers
      oa-app-netgame-wire-rules oa-app-netgame-recording-partials
      oa-app-netgame-launch-binding oa-ui-frontend-multiplayer oa-netgame-match-runtime oa-session-demo
      oa-netgame-console oa-netgame-messages
    PRIVATE oa::extension-sdk oa-app-view-rules oa-base-text oa-data-languages oa-present
      oa-data-map-pack oa-app-map-packs oa-platform-shims oa-netgame-sync oa-netgame-room-loadout
      oa-app-netgame-demo-export oa-formats-zip)
  # Network play's API for the extensions built on it: an extension library
  # that links it links network play's extension too, so the engine lists
  # that extension after network play's.
  add_library(oa-app-netgame-sdk INTERFACE)
  add_library(oa::app::netgame_sdk ALIAS oa-app-netgame-sdk)
  target_link_libraries(oa-app-netgame-sdk INTERFACE oa-app-netgame-launch-binding oa-app-netgame)
endif()

if(BUILD_TESTING)
  oa_add_module_test(netgame-replay-viewer-end tests/replay_viewer_end_test.cpp)
  target_include_directories(oa-netgame-replay-viewer-end-test PRIVATE include)
  target_compile_features(oa-netgame-replay-viewer-end-test PRIVATE cxx_std_20)
  add_executable(oa-netgame-launch-switches-test tests/launch_switches_test.cpp)
  target_link_libraries(oa-netgame-launch-switches-test PRIVATE oa-app-netgame-launch oa-options)
  add_test(NAME net-launch-switches COMMAND oa-netgame-launch-switches-test)
  add_executable(oa-netgame-options-test tests/options_test.cpp)
  target_link_libraries(oa-netgame-options-test PRIVATE oa-app-netgame-options oa-app-game-options oa-netgame oa-options
    oa-test-support)
  add_test(NAME netgame-game-options COMMAND oa-netgame-options-test)
  # The export's line formats, on a small world and without a running app.
  oa_add_module_test(netgame-demo-export tests/demo_export_test.cpp
    PRIVATE oa-app-netgame-demo-export oa-session-demo oa-test-support)
  oa_add_module_test(netgame-launch-file tests/launch_file_test.cpp
    PRIVATE oa-app-netgame-options oa-app-game-options oa-netgame oa-options)
  # The table of launch settings is what --help and docs/command-line.md say;
  # that page's launch files are launches the game takes, and it names every
  # option --help lists. The status stream's options join network play's in
  # --help, as in the game.
  add_executable(oa-netgame-launch-help-test tests/launch_help_test.cpp)
  target_link_libraries(oa-netgame-launch-help-test PRIVATE oa-app-netgame-options oa-app-game-options
    oa-app-automation-options oa-netgame oa-options)
  add_test(NAME netgame-launch-help COMMAND oa-netgame-launch-help-test
    "${PROJECT_SOURCE_DIR}/docs/command-line.md")
  # A launch file the system opens: told by its name or its first bytes, read as it
  # arrives, the start's own launch as -c makes it, its content compared with what
  # runs, and where the running game takes one, refuses one or keeps it waiting.
  oa_add_module_test(netgame-opened-launch tests/opened_launch_test.cpp
    PRIVATE oa-app-netgame-options oa-app-game-options oa-netgame oa-test-support oa-options)
  set_tests_properties(netgame-opened-launch PROPERTIES TIMEOUT 60)
  oa_add_module_test(netgame-close-handlers tests/close_handlers_test.cpp
    PRIVATE oa-app-netgame-launch-binding oa-ui-frontend-state)
  oa_add_module_test(netgame-launch-binding tests/launch_binding_test.cpp
    PRIVATE oa-app-netgame-launch-binding oa-netgame-test-launch)
  set_tests_properties(netgame-close-handlers netgame-launch-binding PROPERTIES TIMEOUT 60)
  # How a game is recorded and where: the plan from the recorder, the command
  # line and the player's setting, the files of a recording being made, a
  # replay and a recorder hack's file finished after a crash, and a game still
  # being played, whose recording a start leaves alone.
  oa_add_module_test(netgame-recording-partials tests/recording_partials_test.cpp
    PRIVATE oa-app-netgame-recording-partials oa-app-shell-user-folder oa-app-headers
      oa-session-demo oa-formats-oademo oa-formats-tad oa-test-support oa-options)
  set_tests_properties(netgame-recording-partials PROPERTIES TIMEOUT 60)
  # The network rules a profile gives; the reference profiles in the folder
  # OA_MOD_PROFILES_DIR names are read when it is set.
  add_executable(oa-netgame-wire-rules-binding-test tests/wire_rules_test.cpp)
  target_link_libraries(oa-netgame-wire-rules-binding-test PRIVATE oa-app-netgame-wire-rules oa-platform-shims)
  add_test(NAME netgame-wire-rules COMMAND oa-netgame-wire-rules-binding-test)
  if(DEFINED OA_MOD_PROFILES_DIR)
    set_tests_properties(netgame-wire-rules PROPERTIES
      ENVIRONMENT "OA_MOD_PROFILES_DIR=${OA_MOD_PROFILES_DIR}")
  endif()
  oa_add_module_test(netgame-traffic-overlay tests/traffic_overlay_test.cpp
    PRIVATE oa-app-netgame-traffic-overlay oa-netgame-match oa-ui-console)
  # The private Runtime names these sources use stay within
  # tools/runtime-surface-baseline.json, which only shrinks as they move
  # behind hooks and declared headers.
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME netgame-runtime-surface COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_runtime_surface.py"
      ${oa_app_netgame_sources})
    set_tests_properties(netgame-runtime-surface PROPERTIES TIMEOUT 60
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
  endif()
endif()

# The checks that run the game networked, over the installation OA_GAME_DIR
# names.
set(oa_netgame_checks "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
if(BUILD_TESTING AND TARGET oa-game AND IS_DIRECTORY "${OA_GAME_DIR}")
  file(MAKE_DIRECTORY "${oa_netgame_checks}")
  # The host's player gives every unit it has; the installation's
  # commanders are in the Commander category, so its commander stays.
  add_test(NAME native-net-loopback COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300
    --preferences-file "${oa_netgame_checks}/net-loopback.conf")
  set_tests_properties(native-net-loopback PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
    FAIL_REGULAR_EXPRESSION "its commander went too")
  # The host's player enters photo mode, holds the picture and leaves.
  # Both worlds still agree.
  add_test(NAME native-net-loopback-photo COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300 --net-loopback-photo
    --preferences-file "${oa_netgame_checks}/net-loopback-photo.conf")
  set_tests_properties(native-net-loopback-photo PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
    FAIL_REGULAR_EXPRESSION "its commander went too")
  # A profile whose machines tell each other how their units stand: the
  # joiner shows the host's building, damage and repairs.
  file(WRITE "${oa_netgame_checks}/remote-health/oamod.yaml" [=[oamod: 1
id: remote-health
name: "Remote health"
version: "1.0"
requires: {base: ta-3.1c, catalogue: 1}
author: {name: unknown}
packaging: {revision: 1, date: 2026-12-31, packager: Open Annihilation}
hacks:
  network.chat-extension-channel: true
  ui.remote-health-sync: true
]=])
  add_test(NAME native-net-loopback-remote-health COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300
    --mod-dir "${oa_netgame_checks}/remote-health"
    --preferences-file "${oa_netgame_checks}/net-loopback-remote-health.conf")
  set_tests_properties(native-net-loopback-remote-health PROPERTIES
    TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
    PASS_REGULAR_EXPRESSION "remote health check: the joiner showed a building")
  # A profile with more than 256 weapon types: the host's extra unit fires,
  # and those shots cross as the wide records.
  add_test(NAME native-net-loopback-wide COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300
    --mod-dir "${CMAKE_BINARY_DIR}/limits-fixture/ridge-wide"
    --net-loopback-shooter RIDGEW300
    --preferences-file "${oa_netgame_checks}/net-loopback-wide.conf")
  set_tests_properties(native-net-loopback-wide PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
    FAIL_REGULAR_EXPRESSION "its commander went too"
    PASS_REGULAR_EXPRESSION "shooter RIDGEW300 fired [1-9][0-9]* / "
    FIXTURES_REQUIRED limits-fixture)
  # A profile that raises only the side limit keeps the narrow weapon records.
  add_test(NAME native-net-loopback-sides COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300
    --mod-dir "${CMAKE_BINARY_DIR}/limits-fixture/ridge-sides"
    --preferences-file "${oa_netgame_checks}/net-loopback-sides.conf")
  set_tests_properties(native-net-loopback-sides PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
    PASS_REGULAR_EXPRESSION "wide records applied 0 / 0"
    FIXTURES_REQUIRED limits-fixture)
  add_test(NAME native-net-loopback-watcher COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300 --net-loopback-watcher
    --preferences-file "${oa_netgame_checks}/net-loopback-watcher.conf")
  set_tests_properties(native-net-loopback-watcher PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
  # Enhanced Mode: the host's player is given 3,000 movers and sends them all
  # south at tick 300. Every route change of that tick crosses as one
  # complete route batch, which the joiner applies whole before the step it
  # belongs to, and the worlds agree; the second check loses 10% of each
  # machine's frames once the movers stand, and every lost part is sent
  # again.
  add_test(NAME native-net-loopback-route-burst COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 900 --enhanced-mode
    --net-loopback-route-burst 3000
    --preferences-file "${oa_netgame_checks}/net-loopback-route-burst.conf")
  set_tests_properties(native-net-loopback-route-burst PROPERTIES
    TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
  add_test(NAME native-net-loopback-route-burst-loss COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 900 --enhanced-mode
    --net-loopback-route-burst 3000 --net-loopback-loss 10
    --preferences-file "${oa_netgame_checks}/net-loopback-route-burst-loss.conf")
  set_tests_properties(native-net-loopback-route-burst-loss PROPERTIES
    TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
  # With Simplified Chinese shown, whose pack turns Unicode chat on, each
  # machine's setup block says it reads chat in UTF-8. The test fixture
  # pack installs first.
  add_test(NAME language-fixture-pack-netgame COMMAND ${CMAKE_COMMAND}
    -DSOURCE=${PROJECT_SOURCE_DIR}/src/data/languages/tests/fixture-packs/zh-Hans
    -DFONT=${OA_TEXT_FONT_TESTS_DIR}/NotoSansCJKsc-Bold-Fixture.otf
    "-DDESTINATIONS=${oa_netgame_checks}/Open Annihilation"
    -P ${PROJECT_SOURCE_DIR}/tools/install_fixture_pack.cmake)
  set_tests_properties(language-fixture-pack-netgame PROPERTIES
    FIXTURES_SETUP language-fixture-pack-netgame TIMEOUT 30)
  add_test(NAME native-net-loopback-unicode-chat COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300
    --preferences-file "${oa_netgame_checks}/net-loopback-unicode-chat.conf" Chinese)
  set_tests_properties(native-net-loopback-unicode-chat PROPERTIES
    TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
    PASS_REGULAR_EXPRESSION "Unicode chat on, setup blocks saying UTF-8 [1-9][0-9]* / [1-9]"
    FAIL_REGULAR_EXPRESSION "its commander went too|check failed|FAILED"
    FIXTURES_REQUIRED language-fixture-pack-netgame)
  # Under a profile that presents the recorder and turns ui.whiteboard on
  # over the installed game, the host's whiteboard marks reach the joiner
  # while the host allies it, with the marker echoed to its log, and not
  # once the alliance is broken.
  file(WRITE "${oa_netgame_checks}/whiteboard.oamod.yaml"
    "oamod: 1\n"
    "id: loopback-whiteboard\n"
    "name: Loopback whiteboard\n"
    "version: \"1.0\"\n"
    "requires: {base: ta-3.1c, catalogue: 1}\n"
    "author: {name: unknown}\n"
    "packaging: {revision: 1, date: 2026-10-04, packager: Open Annihilation}\n"
    "hacks:\n"
    "  recorder.ta-demo-recorder: true\n"
    "  ui.whiteboard: true\n")
  add_test(NAME native-net-loopback-whiteboard COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300
    --mod "${oa_netgame_checks}/whiteboard.oamod.yaml"
    --preferences-file "${oa_netgame_checks}/net-loopback-whiteboard.conf")
  set_tests_properties(native-net-loopback-whiteboard PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
  # Under a profile with the private channel and ui.allied-build-queues, the
  # joiner is told the building its ally on the host's machine has queued.
  file(WRITE "${oa_netgame_checks}/allied-queues.oamod.yaml"
    "oamod: 1\n"
    "id: loopback-allied-queues\n"
    "name: Loopback allied build queues\n"
    "version: \"1.0\"\n"
    "requires: {base: ta-3.1c, catalogue: 1}\n"
    "author: {name: unknown}\n"
    "packaging: {revision: 1, date: 2026-12-31, packager: Open Annihilation}\n"
    "hacks:\n"
    "  network.chat-extension-channel: true\n"
    "  ui.allied-build-queues: true\n")
  add_test(NAME native-net-loopback-allied-queues COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300
    --mod "${oa_netgame_checks}/allied-queues.oamod.yaml"
    --preferences-file "${oa_netgame_checks}/net-loopback-allied-queues.conf")
  set_tests_properties(native-net-loopback-allied-queues PROPERTIES
    TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
    PASS_REGULAR_EXPRESSION "the joiner was told the building its ally queued"
    FAIL_REGULAR_EXPRESSION "check failed|FAILED")
  # Under a profile with the commander start sync over the installed game,
  # the host's start position reaches the joiner at tick 90 and places its
  # copy of the host's commander.
  file(WRITE "${oa_netgame_checks}/commander-sync.oamod.yaml"
    "oamod: 1\n"
    "id: loopback-commander-sync\n"
    "name: Loopback commander start sync\n"
    "version: \"1.0\"\n"
    "requires: {base: ta-3.1c, catalogue: 1}\n"
    "author: {name: unknown}\n"
    "packaging: {revision: 1, date: 2026-12-25, packager: Open Annihilation}\n"
    "hacks:\n"
    "  network.commander-start-sync: true\n")
  add_test(NAME native-net-loopback-commander-sync COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 300
    --mod "${oa_netgame_checks}/commander-sync.oamod.yaml"
    --preferences-file "${oa_netgame_checks}/net-loopback-commander-sync.conf")
  set_tests_properties(native-net-loopback-commander-sync PROPERTIES
    TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
    PASS_REGULAR_EXPRESSION "placed the commander from [1-9]")
  # The host seats a computer player, which builds for 6000 ticks, is given
  # a squad and strikes the joiner's commander; with the watcher, the
  # joiner watches it strike the host's.
  add_test(NAME native-net-loopback-computer COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 6000 --net-loopback-computer
    --preferences-file "${oa_netgame_checks}/net-loopback-computer.conf")
  set_tests_properties(native-net-loopback-computer PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
  add_test(NAME native-net-loopback-computer-watcher COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 6000 --net-loopback-computer
    --net-loopback-watcher
    --preferences-file "${oa_netgame_checks}/net-loopback-computer-watcher.conf")
  set_tests_properties(native-net-loopback-computer-watcher PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
  # Each machine seats one computer player. They build for 6000 ticks in
  # step, the host's strikes the joiner's commander, and the host's recording
  # plays back.
  add_test(NAME native-net-loopback-each-ai COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --headless-check --net-loopback-check 6000 --net-loopback-each-ai
    --net-record "${oa_netgame_checks}/each-ai.tad"
    --preferences-file "${oa_netgame_checks}/net-loopback-each-ai.conf")
  set_tests_properties(native-net-loopback-each-ai PROPERTIES
    TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
    PASS_REGULAR_EXPRESSION "recording played back")
  # The engine's recording hook (open_recording) declines bytes that are no
  # recording and refuses a recording's truncated header; with --play-demo
  # the check would also replay that recording through the replay hooks.
  add_test(NAME native-recording-hook COMMAND oa-game --game-dir "${OA_GAME_DIR}"
    --skip-intro --mute --check-recording-hook
    --preferences-file "${oa_netgame_checks}/recording-hook.conf")
  set_tests_properties(native-recording-hook PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
  # A joiner whose host is not found, through the main loop: "Host not
  # found.  Exiting..." shows, and 4 s later the game leaves and the run ends
  # with no reason and exit status 0.
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    # The host seats one computer on Steady Commander at firm. A seated brain
    # replaces the order tick, so this brain places four frames late in the
    # build window and then stops, and the engine's computer player takes the
    # strike. The log names that seat once, and the loopback's own pass line.
    add_test(NAME native-net-loopback-brain COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_net_brain.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-net-loopback-brain PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    # With fixed starts and a computer player on each machine, both computer
    # seats play a brain that prints every player's start. The machines seat
    # the players in different slots, and both brains read the start the
    # host dealt each player.
    add_test(NAME native-net-loopback-brain-starts COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_net_brain_starts.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-net-loopback-brain-starts PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    # A game kept as a replay: --record-game writes one .oademo that plays
    # clean, the setting on and off give the same trace and the same setup
    # blocks, a game killed part way is finished by the next start, the
    # recorder hack's .tad holds no address sector, and a headless game that
    # asked for no recording writes no Recordings folder.
    add_test(NAME native-replays-record COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_replays_record.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-replays-record PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    # A recording's units and events: two headless plays write the same file,
    # and the digest and summary match a play that writes none.
    # OA_REPLAY_FIXTURES is the recordings folder. Set it with
    # -DOA_REPLAY_FIXTURES=PATH, or with the environment variable of that
    # name when the cache value is still empty. When that path is empty and
    # OA_SUITE is set, the check uses OA_SUITE/fixtures/recordings.
    set(oa_demo_export_fixtures "${OA_REPLAY_FIXTURES}")
    if(oa_demo_export_fixtures STREQUAL "" AND NOT "$ENV{OA_SUITE}" STREQUAL "")
      set(oa_demo_export_fixtures "$ENV{OA_SUITE}/fixtures/recordings")
    endif()
    add_test(NAME native-demo-export COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_demo_export.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}"
      --fixtures "${oa_demo_export_fixtures}")
    set_tests_properties(native-demo-export PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    # A live match's units and events: --match-export changes neither the
    # match nor its recording, a reader following the file takes whole lines
    # only, and the playback export of the match's recording holds the same
    # lines apart from those docs/replays.md lists.
    add_test(NAME native-match-export COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_match_export.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-match-export PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    # Builds read without the map: fixture recordings 720 and 884 match
    # --demo-export, including a run whose user folder does not hold the map.
    add_test(NAME native-replay-builds COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_replay_builds.py"
      --native $<TARGET_FILE:oa-game> --tool $<TARGET_FILE:oa-tool>
      --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}"
      --fixtures "${oa_demo_export_fixtures}")
    set_tests_properties(native-replay-builds PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    # Show Down played from the game's own files, then again with those two
    # files left out of the game folder and installed as a map pack under a
    # different file name. The pack play prints one demo map line and reaches
    # the same digest and summary.
    add_test(NAME native-demo-pack-map COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_demo_pack_map.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}"
      --fixtures "${oa_demo_export_fixtures}"
      --oa-tool $<TARGET_FILE:oa-tool>)
    set_tests_properties(native-demo-pack-map PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    # A skirmish kept as a replay: two built-in computer players on Ashap
    # Plateau write the same trace with and without --record-game, the
    # replay plays to that tick with the same units, kills and losses, and
    # a plain headless skirmish recorded with --give-orders plays back clean.
    # A fight checks kills, metal, energy and features; a saved game and the
    # game loaded from it keep the same trace; ridge-tough plays strict; and
    # losing the window's focus still pauses a recorded skirmish.
    add_test(NAME native-replays-skirmish COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_replays_skirmish.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}"
      --mutator "${PROJECT_SOURCE_DIR}/tests/data/mutators/packages/ridge-tough")
    set_tests_properties(native-replays-skirmish PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    # A campaign mission kept as a replay: Arm Campaign mission 0 for 2400
    # ticks, and mission 8 for 700, write the same trace with and without
    # --record-game. Mission 0 is also recorded to its own victory, through
    # the end screen. Players, features and the tick-0 creates match the
    # replay. A .tad round trip plays strict, and the away-pause check runs
    # on mission 0 while it is recorded.
    add_test(NAME native-replays-campaign COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_replays_campaign.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-replays-campaign PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    # The three computer checks above, with Classic in each computer seat.
    add_test(NAME native-net-loopback-computer-classic COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_classic_swap.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}"
      --brain "${PROJECT_SOURCE_DIR}/brains/classic"
      loopback-computer)
    set_tests_properties(native-net-loopback-computer-classic PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    add_test(NAME native-net-loopback-computer-watcher-classic COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_classic_swap.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}"
      --brain "${PROJECT_SOURCE_DIR}/brains/classic"
      loopback-watcher)
    set_tests_properties(native-net-loopback-computer-watcher-classic PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    add_test(NAME native-net-loopback-each-ai-classic COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_classic_swap.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}"
      --brain "${PROJECT_SOURCE_DIR}/brains/classic"
      loopback-each-ai)
    set_tests_properties(native-net-loopback-each-ai-classic PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      PASS_REGULAR_EXPRESSION "recording played back")
    add_test(NAME native-host-not-found COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_host_not_found.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-host-not-found PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # Games started with --host and --join, each a program of its own over
    # 127.0.0.1: the host's battle room, a join by address with both names
    # listed on both machines, a wrong password refused and the right one
    # joining the game named.
    add_test(NAME native-net-options COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_net_options.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-net-options PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # The host opens Allies from the Tab menu, then surrenders through F2.
    add_test(NAME native-net-host-surrender COMMAND ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_host_surrender.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-net-host-surrender PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # A joiner over loopback is announced. The host speaks with the
    # screen-reader preference on, and the joiner's arrival is an announce
    # note. Nothing on the wire changes.
    add_test(NAME native-room-announce COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_room_announce.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-room-announce PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # The battle room's mutator layer, on two programs: a joiner without the
    # package holds START, and one who has it builds the same layer.
    add_test(NAME native-net-room-mutators COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_room_mutators.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}"
      --source "${PROJECT_SOURCE_DIR}")
    set_tests_properties(native-net-room-mutators PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # The battle room's Enhanced Mode on three programs: a host with the
    # switch on and two guests whose own settings differ all play Revision
    # 1, START waits for every hash, and both guests' recordings carry
    # Revision 1's sector. A guest that announces no revision turns the room
    # Off with a line naming it, the next match plays Off, and its leaving
    # brings Revision 1 back with one line.
    add_test(NAME native-net-room-enhanced COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_room_enhanced.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-net-room-enhanced PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # A guest's Mutators on two programs: a host's room and a guest that
    # joins it and runs --check-guest-mutators. The guest's button stands
    # beside the Enhanced Mode switch in the 3.1c room, grayed, and with the room's controls moved
    # where Total Mayhem's and TA Zero's GUIs put them, meets no control nor
    # the Enhanced Mode switch and stays in the room. The guest's pictures
    # stay in native-checks/guest-mutators for review.
    add_test(NAME native-net-guest-mutators COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_guest_mutators.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}"
      --pictures "${CMAKE_BINARY_DIR}/native-checks/guest-mutators")
    set_tests_properties(native-net-guest-mutators PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # A route burst in a real network game, on two programs with Enhanced
    # Mode: each machine gives its own player 1,000 movers and sends them
    # south at tick 300. Every 300 ticks each player's live units, and once
    # every mover stands, each unit's player, type, cell and health, are the
    # same on both machines, and both print their route batches. The second
    # check starts the guest with -e 10.
    add_test(NAME native-net-route-burst COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_net_route_burst.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-net-route-burst PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      SKIP_RETURN_CODE 77)
    add_test(NAME native-net-route-burst-loss COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_net_route_burst.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}" --guest-loss 10)
    set_tests_properties(native-net-route-burst-loss PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT} SKIP_RETURN_CODE 77)
    # Version reports, commander states and unit identity digests between two
    # programs, under a mod profile the check writes.
    add_test(NAME native-net-unit-checks COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_net_unit_checks.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-net-unit-checks PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # A loopback recording carries the played loadout, and playback applies it
    # or refuses. ridge-art-a changes no units. ridge-tough rewrites the
    # commanders and ridge-add-unit adds one; the loopback reads both over
    # the mutators' layer. The driver installs the packages and writes their
    # origin records.
    add_test(NAME native-replay-mutators COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_replay_mutators.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --art "${PROJECT_SOURCE_DIR}/tests/data/mutators/packages/ridge-art-a"
      --tough "${PROJECT_SOURCE_DIR}/tests/data/mutators/packages/ridge-tough"
      --added "${PROJECT_SOURCE_DIR}/tests/data/mutators/packages/ridge-add-unit"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-replay-mutators PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # A launch file, a launcher's or this game's, opens the battle room on
    # the file's map and rules. A file the game cannot use, or a map or mod
    # it names that is not installed, ends before a window with the status
    # stream's exit line, --list-content --json prints the installed content
    # on standard output with no window, also beside --log-dir, and -n1
    # alone opens the game list of its address.
    add_test(NAME native-launch-file COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_launch_file.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-launch-file PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # A launch file the system opens in the game, as a drop of the file: as the
    # game starts, before its window, it is the start's launch, as -c makes it; at the main
    # menu, from a temporary .txt file as `open -f` writes one, it goes to the
    # same battle room; a file the battle room cannot use opens nothing.
    add_test(NAME native-opened-launch COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_opened_launch.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_netgame_checks}")
    set_tests_properties(native-opened-launch PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
  endif()
endif()
