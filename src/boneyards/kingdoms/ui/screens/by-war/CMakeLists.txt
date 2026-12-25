# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The War Room console: chat, the people in a gathering, the chat areas and pages.
add_library(oa-boneyards-kingdoms-ui-screens-by-war
  src/chat_text.cpp
  src/room_tree.cpp
  src/war_console.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_war ALIAS oa-boneyards-kingdoms-ui-screens-by-war)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-war PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-war
  PUBLIC oa-boneyards-screens oa-boneyards-kingdoms-ui-screens-by-battles
    oa-boneyards-kingdoms-ui-screens-by-gatherings oa-boneyards-kingdoms-ui-screens-by-houses
    oa-boneyards-kingdoms-ui-screens-by-nni oa-boneyards-kingdoms-ui-screens-by-profile oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-kingdoms-ui-gui oa-formats-gui oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-war PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-chat-text-test tests/chat_text_test.cpp)
  target_include_directories(oa-boneyards-kingdoms-chat-text-test PRIVATE src)
  target_link_libraries(oa-boneyards-kingdoms-chat-text-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-war oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-chat-text COMMAND oa-boneyards-kingdoms-chat-text-test)

  # The multiplayer screens over a War Room session a replay answers, which
  # this console's test and the Crusades console's share.
  add_library(oa-boneyards-kingdoms-ui-screens-by-war-stage INTERFACE)
  add_library(oa::boneyards::kingdoms_ui_screens_by_war_stage ALIAS oa-boneyards-kingdoms-ui-screens-by-war-stage)
  target_include_directories(oa-boneyards-kingdoms-ui-screens-by-war-stage INTERFACE tests/include)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-war-stage
    INTERFACE oa-boneyards-kingdoms-warroom oa-kingdoms-app-multiplayer-fixture oa-platform-preferences
      oa-kingdoms-ui-screens-multiplayer oa-platform-shims oa-test-support)

  # The console on the installed screens, over a Rover replay.
  add_executable(oa-boneyards-kingdoms-war-console-test tests/war_console_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-war-console-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-war-stage oa-boneyards-client oa-kingdoms-app
      oa-base-rand15 oa-test-game-data oa-options)
  if(OA_BUILD_PLATFORM)
    # A static link reads in order: the fixture, the game library it uses, the
    # renderer host that library reaches, and the host's pattern.
    target_link_libraries(oa-boneyards-kingdoms-war-console-test PRIVATE
      oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
      oa-app-render-pattern)
  endif()
  oa_copy_text_fonts(oa-boneyards-kingdoms-war-console-test
    "$<TARGET_FILE_DIR:oa-boneyards-kingdoms-war-console-test>")
  target_compile_definitions(oa-boneyards-kingdoms-war-console-test PRIVATE
    "OA_WAR_CONSOLE_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  add_test(NAME kingdoms-boneyards-war-console-data COMMAND oa-boneyards-kingdoms-war-console-test)
  oa_kingdoms_game_data_tests(kingdoms-boneyards-war-console-data)
  set_tests_properties(kingdoms-boneyards-war-console-data PROPERTIES TIMEOUT 60)

  if(TARGET oa-game)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-war-console
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_war_console.py"
        --game $<TARGET_FILE:oa-game>
        --replay "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_war_console.replay")
      if(TEST native-kingdoms-war-console)
        set_tests_properties(native-kingdoms-war-console PROPERTIES TIMEOUT 120)
      endif()
    endif()
  endif()
endif()
