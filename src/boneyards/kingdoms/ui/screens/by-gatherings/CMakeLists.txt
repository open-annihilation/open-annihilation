# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The War Room's gathering, locator and Quick Play screens, on the models the
# shared Boneyards consoles use. The multiplayer screens show them through
# WarRoomDialogue, so only that header's target is linked here. The skirmish
# screens give the installed maps and their pictures, and the battles the codes
# a battle's request sends.
add_library(oa-boneyards-kingdoms-ui-screens-by-gatherings STATIC
  src/gatherings.cpp
  src/locator_rows.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_gatherings
  ALIAS oa-boneyards-kingdoms-ui-screens-by-gatherings)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-gatherings
  PUBLIC oa-boneyards-screens oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-boneyards-kingdoms-ui-screens-by-battles oa-boneyards-kingdoms-ui-screens-by-profile
    oa-formats-gaf oa-kingdoms-present-surface oa-kingdoms-ui-gui oa-kingdoms-ui-screens-skirmish
    oa-options)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-gatherings PUBLIC include)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-gatherings PUBLIC cxx_std_20)

if(BUILD_TESTING)
  # The chat, locator and release rules these screens set, and what stays
  # Total Annihilation's where a game sets none.
  add_executable(oa-boneyards-kingdoms-ui-screens-by-gatherings-rules-test tests/shared_rules_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-gatherings-rules-test
    PRIVATE oa-boneyards-screens oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-gatherings-rules
    COMMAND oa-boneyards-kingdoms-ui-screens-by-gatherings-rules-test)

  # The dialogues on a service that answers as each check says.
  add_executable(oa-boneyards-kingdoms-ui-screens-by-gatherings-test tests/gatherings_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-gatherings-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-gatherings oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-gatherings
    COMMAND oa-boneyards-kingdoms-ui-screens-by-gatherings-test)

  # Every control, on the game's screens, in the session that owns the dialogues.
  add_executable(oa-boneyards-kingdoms-ui-screens-by-gatherings-navigation-test
    tests/navigation_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-gatherings-navigation-test
    PRIVATE oa-boneyards-kingdoms-warroom oa-boneyards-client oa-kingdoms-app-multiplayer-fixture
      oa-kingdoms-ui-screens-multiplayer oa-kingdoms-ui-screens-skirmish oa-test-game-data
      oa-test-support oa-options)
  if(OA_BUILD_PLATFORM)
    # The fixture uses the game library, so the game library is named
    # again before the renderer host and its pattern: a static link reads in order.
    target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-gatherings-navigation-test PRIVATE
      oa-kingdoms-app oa-app-shell-render-host oa-app-render-pattern)
  endif()
  target_compile_definitions(oa-boneyards-kingdoms-ui-screens-by-gatherings-navigation-test PRIVATE
    "OA_FONTS_DIR=\"${OA_FONTS_DIR}\""
    "OA_KINGDOMS_GATHERINGS_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  # The page's fonts stand beside the program, as they do beside the game.
  set_property(GLOBAL PROPERTY
    OA_TEXT_FONT_STAGE_FOLLOWS_oa-boneyards-kingdoms-ui-screens-by-gatherings-navigation-test
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${OA_FONTS_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/fonts")
  oa_copy_text_fonts(oa-boneyards-kingdoms-ui-screens-by-gatherings-navigation-test
    "${CMAKE_CURRENT_BINARY_DIR}")
  add_test(NAME kingdoms-ui-screens-by-gatherings-navigation-data
    COMMAND oa-boneyards-kingdoms-ui-screens-by-gatherings-navigation-test)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-by-gatherings-navigation-data)

  if(TARGET oa-game)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-warroom-gatherings
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_gatherings.py"
        --game $<TARGET_FILE:oa-game>
        --replay "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_gatherings.replay")
      if(TEST native-kingdoms-warroom-gatherings)
        set_tests_properties(native-kingdoms-warroom-gatherings PROPERTIES TIMEOUT 180)
      endif()
    endif()
  endif()
endif()
