# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The automation endpoint (README.md): the automation protocol's codec, its
# token, the device events a client sends, and the endpoint that serves the
# game it is given.

# The automation protocol's frames. Their JSON is oa-formats-json, linked
# publicly so every target that reached it through this library still does.
oa_add_module_library(oa-app-automation-protocol STATIC protocol.cpp
  PUBLIC oa-formats-json
  PRIVATE ZLIB::ZLIB oa-options)

# The loopback address the endpoint listens on, and its token, which name no
# game.
add_library(oa-app-automation-access STATIC listen_address.cpp token.cpp)
add_library(oa::app::automation_access ALIAS oa-app-automation-access)
target_include_directories(oa-app-automation-access PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(oa-app-automation-access PUBLIC cxx_std_20)
target_link_libraries(oa-app-automation-access PRIVATE oa-options oa-platform-random)

# The device events of an input request, read from its JSON, and the steps
# of a file of them, which their check reads without a running game.
add_library(oa-app-automation-input STATIC input_events.cpp input_steps.cpp)
add_library(oa::app::automation_input ALIAS oa-app-automation-input)
target_include_directories(oa-app-automation-input PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(oa-app-automation-input PUBLIC oa-app-automation-protocol PRIVATE oa-options)

# What those events become as SDL events in a game's window
# (device_events.hpp): the automation endpoint pushes them, and so does a
# game that reads its events from a file. Built where SDL is.
if(TARGET SDL3::SDL3)
  add_library(oa-app-automation-device-events STATIC device_events.cpp)
  add_library(oa::app::automation_device_events ALIAS oa-app-automation-device-events)
  target_link_libraries(oa-app-automation-device-events PUBLIC oa-app-automation-input
    oa-app-shell-window-surface SDL3::SDL3)
  # The endpoint itself: its connections, requests, input, pictures and the
  # events every game has. It reads the running game through one table
  # (served_game.hpp) that each game fills, so it links no game.
  add_library(oa-app-automation-endpoint STATIC endpoint.cpp requests.cpp endpoint_input.cpp
    endpoint_events.cpp event_feed.cpp control_report.cpp device_push.cpp frames.cpp tree.cpp
    text.cpp serving.cpp status_stream.cpp)
  add_library(oa::app::automation_endpoint ALIAS oa-app-automation-endpoint)
  target_include_directories(oa-app-automation-endpoint PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_link_libraries(oa-app-automation-endpoint
    PUBLIC oa-app-automation-access oa-app-automation-device-events oa-app-automation-protocol
      oa-app-shell-includes oa-netgame-socket
    PRIVATE oa-ui-kit oa-formats-png oa-platform-shims oa-options oa-present-game-text)
  # hello names the engine's version.
  set_property(SOURCE requests.cpp APPEND
    PROPERTY COMPILE_DEFINITIONS "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")
endif()

if(BUILD_TESTING)
  # The codec over the test vectors kept beside it (tests/vectors, which
  # make_vectors.py there writes), and over malformed input.
  add_executable(oa-app-automation-protocol-test tests/protocol_test.cpp)
  target_link_libraries(oa-app-automation-protocol-test PRIVATE oa-app-automation-protocol
    oa-test-support oa-options)
  add_test(NAME automation-protocol COMMAND oa-app-automation-protocol-test
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/vectors")
  # The device events of input requests, and those that cannot be read.
  add_executable(oa-app-automation-input-test tests/input_test.cpp)
  target_link_libraries(oa-app-automation-input-test PRIVATE oa-app-automation-input
    oa-test-support oa-options)
  if(TARGET oa-app-automation-device-events)
    target_link_libraries(oa-app-automation-input-test PRIVATE oa-app-automation-device-events)
    target_compile_definitions(oa-app-automation-input-test PRIVATE OA_TEST_DEVICE_EVENTS)
  endif()
  add_test(NAME automation-input COMMAND oa-app-automation-input-test)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    # The vectors are the ones make_vectors.py writes.
    add_test(NAME automation-protocol-vectors COMMAND ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/vectors/make_vectors.py" --check)
    set_tests_properties(automation-protocol-vectors PROPERTIES TIMEOUT 60)
  endif()
endif()

# Build the runner even on a builder without the two installations.
# Only register the live journey when both games can start.
if(BUILD_TESTING AND TARGET oa-game)
  add_executable(oa-app-game-journey-test tests/game_journey_test.cpp)
  target_link_libraries(oa-app-game-journey-test PRIVATE SDL3::SDL3 oa-test-support oa-options)
  add_dependencies(oa-app-game-journey-test oa-game)
endif()

# The endpoint in a running game, over the installation OA_GAME_DIR names.
if(BUILD_TESTING AND TARGET oa-game AND IS_DIRECTORY "${OA_GAME_DIR}")
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    set(oa_automation_checks "${CMAKE_CURRENT_BINARY_DIR}/native-checks")
    file(MAKE_DIRECTORY "${oa_automation_checks}")
    # The game started with --fark on the dummy drivers, driven through the
    # endpoint on the main menu: its hello, screen, preferences and quit, a
    # wrong token, a second client and a connection that speaks no frames;
    # then Load Game's message box over its dialog.
    add_test(NAME native-automation-menus COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_automation.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_automation_checks}")
    set_tests_properties(native-automation-menus PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # Settings driven by its controls' names, in a 640x480 window and in a
    # 1920x1080 one: the OA button opens it, a section, a switch's half and
    # a drop-down's item are clicked at their listed rectangles, and OK and
    # Cancel keep and drop what was chosen.
    add_test(NAME native-automation-settings COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_automation_settings.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_automation_checks}")
    set_tests_properties(native-automation-settings PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # Each input family opens the switch from the menu and from Settings.
    if(IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
      add_test(NAME native-games-automation-switch COMMAND oa-app-game-journey-test
        "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/check_native_automation_switch.py"
        $<TARGET_FILE:oa-game> "${OA_GAME_DIR}" "${oa_automation_checks}")
      set_tests_properties(native-games-automation-switch PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
      # Real dummy-driver windows and audio across repeated TA <-> Kingdoms
      # switches in one process, in both starting orders.
      add_test(NAME native-games-switch-roundtrip COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_game_switch_roundtrip.py"
        --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
        --scratch-root "${oa_automation_checks}")
      set_tests_properties(native-games-switch-roundtrip PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software;OA_GAME_DIR=${OA_GAME_DIR};OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
    endif()
    # Each control of Settings, the Library and the key editor pressed at the
    # centre of where it is drawn, at every Interface size and Window size
    # Settings offers, in the classic look and the modern one: it takes the
    # press there, a drop-down opens and a switch's half is chosen.
    add_test(NAME native-automation-hit-areas COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_automation_hit_areas.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_automation_checks}")
    set_tests_properties(native-automation-hit-areas PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # Input through the endpoint: a typed address reaching the TCP/IP
    # dialog's field, an arrow key the endpoint holds scrolling a
    # skirmish's camera, as the keyboard's does, and the match saved under a
    # typed name that Load Game then lists.
    # A build with the address sanitizer keeps the memory it frees, so the
    # game's memory is not judged there while input waits.
    set(oa_automation_input_sanitized)
    if(OA_SANITIZERS)
      set(oa_automation_input_sanitized --sanitized)
    endif()
    add_test(NAME native-automation-input COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_automation_input.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_automation_checks}" ${oa_automation_input_sanitized})
    set_tests_properties(native-automation-input PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # The frames the game presents on the main menu, in a window the canvas
    # fills and in one it is drawn larger in: whole, as PNG files, as
    # regions and as hashes, against the frame the game composed.
    add_test(NAME native-automation-frame COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_automation_frame.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_automation_checks}")
    set_tests_properties(native-automation-frame PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # The menus after Screen Size changes, on the menus and in a match:
    # clicks sent in the window's own pixels, at points worked out from the
    # window's size alone, press the buttons where they are drawn.
    add_test(NAME native-automation-screen-size COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_automation_screen_size.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_automation_checks}")
    set_tests_properties(native-automation-screen-size PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # A recorded network game played back in the main loop with --fark and a
    # client reading the match, its digest, the room and every event at
    # every frame plays the same ticks as without the endpoint.
    add_test(NAME native-automation-digest COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_automation_digest.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_automation_checks}")
    set_tests_properties(native-automation-digest PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # The MCP server (tools/mcp), started as an MCP client starts it, starts
    # the game on the dummy drivers and drives it through the endpoint: from
    # the main menu to Single Player and back, with a picture and the screen
    # events, and quits it.
    add_test(NAME native-mcp-server COMMAND ${Python3_EXECUTABLE}
      "${PROJECT_SOURCE_DIR}/tools/check_native_mcp_server.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_automation_checks}")
    set_tests_properties(native-mcp-server PROPERTIES TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    # A skirmish with --status-stdout --quit-after-game: hello, a screen, the
    # match starting, game_over with each player's result, and exit, and
    # nothing else on standard output. The process exits 0.
    add_test(NAME native-status-stdout COMMAND ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_status.py"
      --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
      --scratch-root "${oa_automation_checks}")
    set_tests_properties(native-status-stdout PROPERTIES
      TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT}
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    # An extension's window: the endpoint lists its controls, a click on its
    # button reaches it, and its clock reads the fixed clock's step. Only a
    # build that combines the window fixture runs it.
    if(OA_RECORD_EXTENSION_HOOKS)
      add_test(NAME native-automation-extension-windows COMMAND ${Python3_EXECUTABLE}
        "${PROJECT_SOURCE_DIR}/tools/check_native_automation_windows.py"
        --native $<TARGET_FILE:oa-game> --game-dir "${OA_GAME_DIR}"
        --scratch-root "${oa_automation_checks}")
      set_tests_properties(native-automation-extension-windows PROPERTIES
        TIMEOUT ${OA_NATIVE_CHECK_TIMEOUT})
    endif()
  endif()
endif()
