# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The extension boundary's own tests: a unit that sees Runtime with other
# members than oa-game's fails to link, and, in a build configured with
# -DOA_RECORD_EXTENSION_HOOKS=ON, two test extensions record the calls of
# every hook of the two extension tables and show that oa-game calls them,
# combined with network play's extension as extension.hpp says: the
# recorder, which fills every hook but those one extension at most may fill
# (network play fills them), and the follower, whose library links the
# recorder's and which fills the same hooks. The game lists network play
# first, then the recorder; the follower is registered before the recorder
# and listed after it all the same. The recorder also adds one Runtime
# member through OA_RUNTIME_EXTENSION_MEMBERS, so that the mechanism is
# built while it exists. The same builds combine a third test extension,
# the Kit fixture, which uses the OA UI kit through the table alone: a
# Settings page, a kit screen, a prompt and the match overlay's kit calls
# (version 15). A fourth, the shell probe, is registered with GAME shell
# and links the Kit fixture, so the list places it last. It records each
# shell hook as "shell.<hook>" and takes nothing. Added by the top-level
# project after network play and before it applies the members header,
# which this directory names for the recorder.
if(NOT TARGET oa-game)
  return()
endif()

option(OA_RECORD_EXTENSION_HOOKS
  "Build oa-game with the recorder test extensions, which record every hook's calls" OFF)
if(OA_RECORD_EXTENSION_HOOKS)
  set(OA_RUNTIME_EXTENSION_MEMBERS "${CMAKE_CURRENT_SOURCE_DIR}/recorder_runtime_members.hpp" PARENT_SCOPE)
  # The calls themselves are kept apart from the recorder, whose library
  # needs the whole game: the tests of Kingdoms' app link the Kingdoms half.
  add_library(oa-extension-hook-record STATIC hook_record.cpp)
  add_library(oa::extension::hook_record ALIAS oa-extension-hook-record)
  target_link_libraries(oa-extension-hook-record PRIVATE oa-options)
  add_library(oa-extension-recorder STATIC recorder.cpp)
  add_library(oa::extension::recorder ALIAS oa-extension-recorder)
  target_link_libraries(oa-extension-recorder PUBLIC oa-extension-hook-record
    PRIVATE oa::extension::sdk oa-options)
  add_library(oa-extension-recorder-follower STATIC follower.cpp)
  add_library(oa::extension::recorder_follower ALIAS oa-extension-recorder-follower)
  target_link_libraries(oa-extension-recorder-follower PRIVATE oa-extension-recorder oa::app::headers
    oa-options)
  oa_add_extension(oa-extension-recorder-follower INIT oa_extension_init_recorder_follower
    SHELL_INIT oa_extension_init_recorder_follower_shell)
  oa_add_extension(oa-extension-recorder INIT oa_extension_init_recorder
    SHELL_INIT oa_extension_init_recorder_shell)
  # The recorder's Kingdoms half, which fills Kingdoms' table.
  add_library(oa-extension-kingdoms-recorder STATIC kingdoms_recorder.cpp)
  add_library(oa::extension::kingdoms_recorder ALIAS oa-extension-kingdoms-recorder)
  target_link_libraries(oa-extension-kingdoms-recorder PRIVATE oa-extension-hook-record
    oa::kingdoms::app::extension oa-options)
  oa_add_extension(oa-extension-kingdoms-recorder INIT oa_extension_init_kingdoms_recorder
    SHELL_INIT oa_extension_init_kingdoms_recorder_shell GAME kingdoms)
  # The Kit fixture (kit_fixture.cpp). oa/app/app.hpp, which names the main
  # menu, needs the headers of the libraries it uses.
  add_library(oa-extension-kit-fixture STATIC kit_fixture.cpp)
  add_library(oa::extension::kit_fixture ALIAS oa-extension-kit-fixture)
  target_compile_features(oa-extension-kit-fixture PRIVATE cxx_std_20)
  target_link_libraries(oa-extension-kit-fixture PRIVATE oa-app-headers oa-app-command-line
    oa-ui-frontend-renderer oa-ui-frontend-state oa-sim-scenario oa-ui-screen-registry oa-ui-kit
    oa-options)
  oa_add_extension(oa-extension-kit-fixture INIT oa_extension_init_kit_fixture
    SHELL_INIT oa_extension_init_kit_fixture_shell)
  # Last in the list: it links the Kit fixture and the recorder, and it is
  # registered after both. GAME shell fills only the shell table.
  add_library(oa-extension-shell-probe STATIC shell_probe.cpp)
  add_library(oa::extension::shell_probe ALIAS oa-extension-shell-probe)
  target_link_libraries(oa-extension-shell-probe PRIVATE oa-extension-recorder
    oa-extension-kit-fixture oa-app-headers)
  oa_add_extension(oa-extension-shell-probe INIT oa_extension_init_shell_probe GAME shell)
  if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      set(oa_hooks_scratch "${CMAKE_CURRENT_BINARY_DIR}/hooks")
      # The option hooks, through --help, the -r switch, an unknown option,
      # a missing game directory and a second frontend_game, which stops
      # the start; no game data needed.
      add_test(NAME extension-hooks-options COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/check_hooks.py" --runs options
        --game $<TARGET_FILE:oa-game> --scratch-root "${oa_hooks_scratch}")
      # The rest, in headless, interactive and check runs over the
      # installation OA_GAME_DIR names.
      oa_add_game_data_test(extension-hooks-game ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/check_hooks.py" --runs game
        --game $<TARGET_FILE:oa-game> --scratch-root "${oa_hooks_scratch}"
        --skip-code ${OA_GAME_DATA_SKIP_CODE})
      set_tests_properties(extension-hooks-options PROPERTIES TIMEOUT 120)
      set_tests_properties(extension-hooks-game PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
      # The order of both games' calls: Kingdoms' menu, a battle of it, and a
      # process that plays Total Annihilation, Kingdoms and Total
      # Annihilation again.
      if(IS_DIRECTORY "${OA_GAME_DIR}" AND IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
        add_test(NAME games-extension-hooks COMMAND ${Python3_EXECUTABLE}
          "${CMAKE_CURRENT_SOURCE_DIR}/check_hooks.py" --runs both
          --game $<TARGET_FILE:oa-game> --scratch-root "${oa_hooks_scratch}"
          --skip-code ${OA_GAME_DATA_SKIP_CODE})
        set_tests_properties(games-extension-hooks PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
          SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE}
          ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
      endif()
      # The Kit fixture's Settings page, kit screen and prompt in 640x480,
      # 1280x720 and 1920x1080 windows, driven through the automation
      # endpoint, and its chip over a headless match's battlefield, over the
      # installation OA_GAME_DIR names. Each run makes its own folder.
      oa_add_game_data_test(extension-kit ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/check_kit_fixture.py"
        --game $<TARGET_FILE:oa-game> --scratch-root "${CMAKE_CURRENT_BINARY_DIR}/kit"
        --skip-code ${OA_GAME_DATA_SKIP_CODE})
      set_tests_properties(extension-kit PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    endif()
  endif()
endif()

if(BUILD_TESTING)
  # A Total Annihilation extension stays unfilled, and holds no state, while
  # its list is stopped, and the shell's session hooks are called for the
  # extensions of the session's game. No game data and no window.
  add_executable(oa-extension-game-activation game_activation.cpp)
  target_link_libraries(oa-extension-game-activation PRIVATE oa-app-extensions oa-app-command-line
    oa-ui-console oa-ui-hud oa-sim-messages oa-options oa-test-support)
  add_test(NAME extension-game-activation COMMAND oa-extension-game-activation)
  # A Kingdoms extension is called only while its own list is running. A
  # Total Annihilation list can be active beside it and does not call it.
  # No game data and no window.
  add_executable(oa-extension-kingdoms-activation kingdoms_activation.cpp)
  target_link_libraries(oa-extension-kingdoms-activation PRIVATE oa-app-extensions
    oa-app-command-line oa-ui-console oa-ui-hud oa-sim-messages oa-options oa-test-support
    oa-kingdoms-app)
  add_test(NAME extension-kingdoms-activation COMMAND oa-extension-kingdoms-activation)
  # A unit compiled with a members header, linked with the layout marker
  # compiled without one, as oa-game's would be in another build: the link
  # must fail on the marker of the layout the unit sees. Built only by the
  # test, from the libraries oa-game's sources use, without the SDK and the
  # members definition it may carry.
  add_executable(oa-extension-layout-mismatch EXCLUDE_FROM_ALL
    layout_mismatch.cpp "${open_annihilation_SOURCE_DIR}/src/totala/app/extension_members.cpp")
  target_link_libraries(oa-extension-layout-mismatch PRIVATE oa-app-headers)
  target_link_libraries(oa-extension-layout-mismatch PRIVATE oa-ui-display-layout)
  target_link_libraries(oa-extension-layout-mismatch PRIVATE SDL3::SDL3 ${oa_game_libraries} oa-ui-frontend-dialogs)
  set_source_files_properties(layout_mismatch.cpp PROPERTIES COMPILE_DEFINITIONS
    "OA_RUNTIME_EXTENSION_MEMBERS=\"${CMAKE_CURRENT_SOURCE_DIR}/layout_mismatch_members.hpp\"")
  # The build runs in this build tree, so no other test runs beside it.
  add_test(NAME extension-layout-mismatch COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_BINARY_DIR}" -DTARGET=oa-extension-layout-mismatch
    "-DSYMBOL=runtime_layout_with_extension_members|oa_runtime_layout" "-DCONFIG=$<CONFIG>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_link_failure.cmake")
  set_tests_properties(extension-layout-mismatch PROPERTIES TIMEOUT 600 RUN_SERIAL TRUE)
endif()

# A Kingdoms test extension, off in the shipped game and in the default
# build, as OA_RECORD_EXTENSION_HOOKS is for the Total Annihilation recorder.
# It links only oa::kingdoms::app::extension, so the header comes from that
# target. The native check starts --game kingdoms and requires the init
# line, then --game totala and requires the probe file to stay absent.
# Removing the list of extensions from the Kingdoms start drops the init
# line and this check fails.
option(OA_KINGDOMS_EXTENSION_PROBE
  "Build the Kingdoms test extension and the check that it runs only for Kingdoms" OFF)
if(OA_KINGDOMS_EXTENSION_PROBE OR BUILD_TESTING)
  # Compiled in every build with tests, so that it follows the table.
  add_library(oa-kingdoms-extension-probe STATIC kingdoms_probe.cpp)
  add_library(oa::kingdoms::extension::probe ALIAS oa-kingdoms-extension-probe)
  target_compile_features(oa-kingdoms-extension-probe PRIVATE cxx_std_20)
  target_link_libraries(oa-kingdoms-extension-probe PRIVATE oa::kingdoms::app::extension
    oa::platform::shims)
endif()
if(OA_KINGDOMS_EXTENSION_PROBE)
  oa_add_extension(oa-kingdoms-extension-probe INIT oa_kingdoms_extension_probe_init GAME kingdoms)
  if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-extension-probe ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/check_native_kingdoms_probe.py"
        --game $<TARGET_FILE:oa-game>
        --scratch "${CMAKE_CURRENT_BINARY_DIR}/kingdoms-probe")
      if(TEST native-kingdoms-extension-probe)
        set_tests_properties(native-kingdoms-extension-probe PROPERTIES TIMEOUT 240)
        set_property(TEST native-kingdoms-extension-probe APPEND PROPERTY
          ENVIRONMENT "OA_GAME_DIR=${OA_GAME_DIR}")
      endif()
    endif()
  endif()
endif()
