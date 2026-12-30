# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Total Annihilation as the automation endpoint serves it (README.md): the
# options, what the endpoint reports of the game, and the extension
# oa-app-automation, which the top-level CMakeLists.txt registers with
# oa_add_extension in every build.

# The endpoint's options and their checks, which their check runs without a
# running game. A launch's status block turns the status stream on: network
# play reads the launch and keeps the block, and its options do not link back.
add_library(oa-app-automation-options STATIC options.cpp)
add_library(oa::app::automation_options ALIAS oa-app-automation-options)
target_include_directories(oa-app-automation-options PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
# oa/app/app.hpp, which names the run's options, needs the headers of the
# libraries it uses.
target_link_libraries(oa-app-automation-options PUBLIC oa-app-automation-access oa-app-headers
  oa-app-command-line oa-ui-frontend-renderer oa-ui-frontend-state oa-sim-scenario
  oa-ui-screen-registry
  PRIVATE oa-options oa-app-netgame-options)

if(TARGET oa-game)
  # A window the automation check drives: one button and the idle clock on
  # the main menu, listed by the endpoint when --fixture-window is given. It
  # is a test extension, so only a build configured with
  # -DOA_RECORD_EXTENSION_HOOKS=ON, which combines the test extensions of
  # tests/extension, combines it; the game players get combines none.
  if(OA_RECORD_EXTENSION_HOOKS)
    add_library(oa-app-automation-window-fixture STATIC window_fixture.cpp)
    add_library(oa::app::automation_window_fixture ALIAS oa-app-automation-window-fixture)
    target_compile_features(oa-app-automation-window-fixture PRIVATE cxx_std_20)
    # oa/app/app.hpp, which names the main menu, needs the headers of the
    # libraries it uses.
    target_link_libraries(oa-app-automation-window-fixture PRIVATE oa-app-headers
      oa-app-command-line oa-ui-frontend-renderer oa-ui-frontend-state oa-sim-scenario
      oa-ui-screen-registry oa-options)
    oa_add_extension(oa-app-automation-window-fixture INIT oa_extension_init_window_fixture
      SHELL_INIT oa_extension_init_window_fixture_shell)
  endif()
  # What the endpoint reports of a match and of the battle room, read from
  # the canonical records and the multiplayer screens' lobby alone, so that
  # their check runs without a running game. The events it learns live in
  # the shared core.
  add_library(oa-app-automation-reports STATIC reports.cpp)
  add_library(oa::app::automation_reports ALIAS oa-app-automation-reports)
  target_include_directories(oa-app-automation-reports PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(oa-app-automation-reports
    PUBLIC oa-app-automation-protocol oa-core-types
    PRIVATE oa-ui-frontend-multiplayer oa-sim-messages oa-sim-scenario oa-options)
  # What --fark and the MCP server share of Total Annihilation: the control
  # listing, the screen names, input injection, frame capture and encoding,
  # and the events learned by comparing what the game holds from frame to frame.
  # The options library is linked so app.hpp, which names the screens, can
  # be included: it needs the headers that library publishes.
  add_library(oa-app-automation-core STATIC controls.cpp input.cpp events.cpp screen.cpp
    chords.cpp view.cpp shots.cpp)
  add_library(oa::app::automation_core ALIAS oa-app-automation-core)
  target_include_directories(oa-app-automation-core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_link_libraries(oa-app-automation-core
    PUBLIC oa-app-automation-reports oa-app-automation-endpoint
    PRIVATE oa-app-automation-input oa-app-automation-options
      oa-app-headers
      oa-ui-frontend-multiplayer oa-ui-frontend-renderer
      oa-ui-key-bindings
      oa-sim-messages oa-formats-png SDL3::SDL3)
  # What the game sends to the status stream: the same events, on standard
  # output or in a file, with no socket.
  add_library(oa-app-automation-status STATIC status.cpp)
  add_library(oa::app::automation_status ALIAS oa-app-automation-status)
  target_include_directories(oa-app-automation-status PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(oa-app-automation-status
    PUBLIC oa-app-automation-core
    PRIVATE oa-app-automation-options)
  # The extension's hooks, and Total Annihilation as the endpoint serves it.
  # It reads the game through the check host and the automation host
  # (check_host.hpp, automation_host.hpp) and reaches no Runtime member. The
  # listing and events are the shared core's.
  add_library(oa-app-automation STATIC extension.cpp totala_game.cpp)
  add_library(oa::app::automation ALIAS oa-app-automation)
  target_link_libraries(oa-app-automation PRIVATE oa-app-automation-endpoint
    oa-app-automation-options oa-app-automation-reports
    oa-app-automation-status oa-app-automation-core oa-app-headers
    oa-app-game-files-folder oa-ui-frontend-multiplayer oa-ui-frontend-renderer
    oa-core-types SDL3::SDL3 oa-options oa-platform-shims)
endif()

if(BUILD_TESTING)
  # The endpoint's options through oa-game's command line, the engine
  # options a run with the endpoint refuses, and its token.
  add_executable(oa-app-automation-options-test tests/options_test.cpp)
  target_link_libraries(oa-app-automation-options-test PRIVATE oa-app-automation-options
    oa-app-netgame-options oa-app-game-options oa-test-support oa-options)
  add_test(NAME automation-options COMMAND oa-app-automation-options-test)
  if(TARGET oa-app-automation-reports)
    # The match and room answers and the events, over records and a lobby
    # the check builds: what each writes, and that none changes the game.
    add_executable(oa-app-automation-reports-test tests/reports_test.cpp)
    target_link_libraries(oa-app-automation-reports-test PRIVATE oa-app-automation-core
      oa-app-automation-protocol oa-ui-frontend-multiplayer oa-sim-scenario
      oa-test-support oa-options)
    add_test(NAME automation-reports COMMAND oa-app-automation-reports-test)
  endif()
  if(TARGET oa-app-automation-status)
    # Status lines: hello, one event, one exit, and how a match's seats ended.
    add_executable(oa-app-automation-status-test tests/status_test.cpp)
    target_link_libraries(oa-app-automation-status-test PRIVATE oa-app-automation-status
      oa-app-automation-options oa-platform-shims oa-test-support oa-options)
    add_test(NAME automation-status COMMAND oa-app-automation-status-test)
  endif()
  if(TARGET oa-app-automation-core)
    # The control tree: each control's parent, and a dialog over a screen.
    add_executable(oa-app-automation-tree-test tests/tree_test.cpp)
    target_link_libraries(oa-app-automation-tree-test PRIVATE oa-app-automation-core
      oa-app-headers oa-test-support oa-options)
    add_test(NAME automation-tree COMMAND oa-app-automation-tree-test)
    if(TARGET oa-platform-screen-reader)
      # The screen-reader tree of one listing: each role, a dialog named from
      # its label, rows adopted by a container listed after them, and the
      # nodes read back through AccessKit's C API.
      add_executable(oa-app-screen-reader-tree-test tests/screen_reader_tree_test.cpp)
      target_link_libraries(oa-app-screen-reader-tree-test PRIVATE oa-app-automation-core
        oa-app-screen-reader-tree
        oa-platform-screen-reader oa-app-headers SDL3::SDL3 oa-test-support oa-options)
      if(MSVC AND NOT OA_SCREEN_READER_COMPILED_OUT)
        target_compile_options(oa-app-screen-reader-tree-test PRIVATE /external:W0)
      endif()
      oa_copy_accesskit_dll(oa-app-screen-reader-tree-test)
      add_test(NAME screen-reader-tree COMMAND oa-app-screen-reader-tree-test)
      set_tests_properties(screen-reader-tree PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
    endif()
    # A chord's keys, and an action id resolved from the registry's defaults.
    add_executable(oa-app-automation-chords-test tests/chords_test.cpp)
    target_link_libraries(oa-app-automation-chords-test PRIVATE oa-app-automation-core
      oa-ui-key-bindings oa-test-support oa-options)
    add_test(NAME automation-chords COMMAND oa-app-automation-chords-test)
  endif()
endif()
