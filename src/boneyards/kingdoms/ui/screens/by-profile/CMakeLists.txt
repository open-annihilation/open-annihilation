# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# War Room player profiles: the view, edit and registration dialogues over the
# shared Boneyards service, and the installed pages the view dialogue shows.
# The multiplayer screens show them through WarRoomDialogue; the shared panel
# parts find, read and hide their controls.
add_library(oa-boneyards-kingdoms-ui-screens-by-profile
  src/by_profile.cpp
  src/profile_page.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_profile ALIAS oa-boneyards-kingdoms-ui-screens-by-profile)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-profile PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-profile
  PUBLIC oa-boneyards-html oa-boneyards-screens oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-base-text oa-boneyards-html-host-fonts oa-boneyards-platform-fonts
    oa-formats-tsf oa-kingdoms-present-core oa-kingdoms-ui-gui oa-platform-shims oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-profile PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-profile-test tests/profile_dialogues_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-profile-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-profile oa-boneyards-client oa-boneyards-rover
      oa-boneyards-html oa-kingdoms-ui-screens-multiplayer oa-platform-shims oa-test-support
      oa-test-game-data oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-ui-screens-by-profile-test PRIVATE
    "OA_FONTS_DIR=\"${OA_FONTS_DIR}\""
    "OA_BY_PROFILE_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\"")
  add_test(NAME boneyards-kingdoms-ui-screens-by-profile
    COMMAND oa-boneyards-kingdoms-ui-screens-by-profile-test)
  add_test(NAME kingdoms-ui-screens-by-profile-data
    COMMAND oa-boneyards-kingdoms-ui-screens-by-profile-test --data)
  set_tests_properties(boneyards-kingdoms-ui-screens-by-profile
    kingdoms-ui-screens-by-profile-data PROPERTIES TIMEOUT 60)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-by-profile-data)

  if(TARGET oa-game)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-warroom-biography
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_biography.py"
        --game $<TARGET_FILE:oa-game>)
      if(TEST native-kingdoms-warroom-biography)
        set_tests_properties(native-kingdoms-warroom-biography PROPERTIES TIMEOUT 180)
      endif()
    endif()
  endif()
endif()
