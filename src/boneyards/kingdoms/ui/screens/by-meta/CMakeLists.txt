# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Darien Crusades' meta console, its leave box and its war room views.
oa_add_module_library(oa-boneyards-kingdoms-ui-screens-by-meta src/capture_scale.cpp
  src/map_view.cpp src/meta_console.cpp
  PUBLIC oa-boneyards-screens oa-boneyards-kingdoms-crusades
    oa-boneyards-kingdoms-ui-screens-by-nni oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-base-game-loop oa-base-rand15 oa-base-text oa-kingdoms-ui-gui
    oa-kingdoms-ui-screens-skirmish oa-formats-gui oa-formats-fnt oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-boneyards-meta-console-data tests/meta_console_test.cpp
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-war-stage oa-boneyards-client oa-kingdoms-app
      oa-data-languages oa-platform-preferences oa-test-game-data oa-options)
  if(OA_BUILD_PLATFORM)
    # A static link reads in order: the fixture, the game library it uses, the
    # renderer host that library reaches, and the host's pattern.
    target_link_libraries(oa-kingdoms-boneyards-meta-console-data-test PRIVATE
      oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
      oa-app-render-pattern)
  endif()
  oa_copy_text_fonts(oa-kingdoms-boneyards-meta-console-data-test
    "$<TARGET_FILE_DIR:oa-kingdoms-boneyards-meta-console-data-test>")
  target_compile_definitions(oa-kingdoms-boneyards-meta-console-data-test PRIVATE
    "OA_META_TEST_DATA=\"${CMAKE_CURRENT_SOURCE_DIR}/tests/data\""
    "OA_META_CATALOGUE=\"${PROJECT_SOURCE_DIR}/languages/interface.tdf\"")
  # The map window's rules, on cases with known answers.
  oa_add_module_test(boneyards-kingdoms-meta-map-view tests/map_view_test.cpp
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-meta oa-test-support oa-options)
  target_include_directories(oa-boneyards-kingdoms-meta-map-view-test PRIVATE src)
  oa_add_module_test(boneyards-kingdoms-meta-capture-scale tests/capture_scale_test.cpp
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-meta oa-test-support oa-options)
  target_include_directories(oa-boneyards-kingdoms-meta-capture-scale-test PRIVATE src)
  oa_add_module_test(boneyards-kingdoms-meta-dialogue tests/meta_dialogue_test.cpp
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-meta oa-formats-gui oa-formats-hpi
      oa-kingdoms-data-languages oa-test-support oa-options)
  target_include_directories(oa-boneyards-kingdoms-meta-dialogue-test PRIVATE src)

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
