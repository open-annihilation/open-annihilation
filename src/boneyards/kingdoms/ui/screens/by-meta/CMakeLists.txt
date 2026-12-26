# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Darien Crusades' meta console, its leave box and its war room views.
add_library(oa-boneyards-kingdoms-ui-screens-by-meta
  src/capture_scale.cpp
  src/map_view.cpp
  src/meta_console.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_meta ALIAS oa-boneyards-kingdoms-ui-screens-by-meta)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-meta PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-meta
  PUBLIC oa-boneyards-screens oa-boneyards-kingdoms-crusades
    oa-boneyards-kingdoms-ui-screens-by-nni oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-base-game-loop oa-base-rand15 oa-kingdoms-ui-gui oa-formats-gui oa-formats-fnt oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-meta PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-meta-test tests/meta_console_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-meta-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-war-stage oa-boneyards-client oa-kingdoms-app
      oa-data-languages oa-platform-preferences oa-test-game-data oa-options)
  if(OA_BUILD_PLATFORM)
    # A static link reads in order: the fixture, the game library it uses, the
    # renderer host that library reaches, and the host's pattern.
    target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-meta-test PRIVATE
      oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
      oa-app-render-pattern)
  endif()
  oa_copy_text_fonts(oa-boneyards-kingdoms-ui-screens-by-meta-test
    "$<TARGET_FILE_DIR:oa-boneyards-kingdoms-ui-screens-by-meta-test>")
  target_compile_definitions(oa-boneyards-kingdoms-ui-screens-by-meta-test PRIVATE
    "OA_META_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\""
    "OA_META_CATALOGUE=\"${PROJECT_SOURCE_DIR}/languages/interface.tdf\"")
  # The map window's rules, on cases with known answers.
  add_executable(oa-boneyards-kingdoms-meta-map-view-test tests/map_view_test.cpp)
  target_include_directories(oa-boneyards-kingdoms-meta-map-view-test PRIVATE src)
  target_link_libraries(oa-boneyards-kingdoms-meta-map-view-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-meta oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-meta-map-view COMMAND oa-boneyards-kingdoms-meta-map-view-test)
  add_executable(oa-boneyards-kingdoms-meta-capture-scale-test tests/capture_scale_test.cpp)
  target_include_directories(oa-boneyards-kingdoms-meta-capture-scale-test PRIVATE src)
  target_link_libraries(oa-boneyards-kingdoms-meta-capture-scale-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-meta oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-meta-capture-scale COMMAND oa-boneyards-kingdoms-meta-capture-scale-test)
  add_executable(oa-boneyards-kingdoms-meta-dialogue-test tests/meta_dialogue_test.cpp)
  target_include_directories(oa-boneyards-kingdoms-meta-dialogue-test PRIVATE src)
  target_link_libraries(oa-boneyards-kingdoms-meta-dialogue-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-meta oa-formats-gui oa-formats-hpi
      oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-meta-dialogue COMMAND oa-boneyards-kingdoms-meta-dialogue-test)

  add_test(NAME kingdoms-boneyards-meta-console-data COMMAND oa-boneyards-kingdoms-ui-screens-by-meta-test)
  oa_kingdoms_game_data_tests(kingdoms-boneyards-meta-console-data)
  set_tests_properties(kingdoms-boneyards-meta-console-data PROPERTIES TIMEOUT 120)

  if(TARGET oa-game)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-warroom-crusades
        ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_crusades.py"
        --game $<TARGET_FILE:oa-game>
        --replay "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/kingdoms_meta_console.replay")
      if(TEST native-kingdoms-warroom-crusades)
        set_tests_properties(native-kingdoms-warroom-crusades PROPERTIES TIMEOUT 300)
      endif()
    endif()
  endif()
endif()
