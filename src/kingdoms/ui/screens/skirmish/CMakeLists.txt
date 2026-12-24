# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Installed Kingdoms skirmish setup screens.
add_library(oa-kingdoms-ui-screens-skirmish src/skirmish.cpp src/dialogs.cpp src/setup.cpp src/preview.cpp src/room.cpp src/room_controls.cpp src/seating.cpp src/slider.cpp)
add_library(oa::kingdoms::ui::screens_skirmish ALIAS oa-kingdoms-ui-screens-skirmish)
target_include_directories(oa-kingdoms-ui-screens-skirmish PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-skirmish
  PUBLIC oa-kingdoms-data-campaign-runtime oa-kingdoms-platform oa-kingdoms-core-game oa-formats-gui oa-formats-hpi oa-formats-tnt oa-kingdoms-present-surface oa-kingdoms-present-terrain
    oa-ui-brain-picker
  PRIVATE oa-options oa-platform-shims oa-kingdoms-netgame-lobby oa-kingdoms-sim-core oa-kingdoms-data-tdf oa-kingdoms-ui-frontend oa-kingdoms-ui-frontend-players oa-kingdoms-ui-gui
    oa-kingdoms-ui-multiplayer oa-kingdoms-data-defs-sides oa-kingdoms-data-languages oa-kingdoms-ui-language oa-kingdoms-sim-ai
    oa-base-text oa-kingdoms-present-blit oa-formats-tdf oa-formats-ota oa-kingdoms-present-palette
    oa-data-limits oa-kingdoms-ui-screens-campaign)
target_compile_features(oa-kingdoms-ui-screens-skirmish PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-skirmish-test tests/skirmish_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-skirmish-test PRIVATE
    oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-gui oa-kingdoms-data-languages oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-ui-screens-skirmish-data COMMAND oa-kingdoms-ui-screens-skirmish-test)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-data)
  add_executable(oa-kingdoms-ui-screens-skirmish-dialogs-test tests/dialogs_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-skirmish-dialogs-test PRIVATE
    oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-gui oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-ui-screens-skirmish-dialogs COMMAND oa-kingdoms-ui-screens-skirmish-dialogs-test)
  add_test(NAME kingdoms-ui-screens-skirmish-dialogs-data COMMAND oa-kingdoms-ui-screens-skirmish-dialogs-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-dialogs-data)
  add_executable(oa-kingdoms-ui-screens-skirmish-room-test tests/room_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-skirmish-room-test PRIVATE
    oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-gui oa-kingdoms-sim-core oa-kingdoms-core-net oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-ui-screens-skirmish-room COMMAND oa-kingdoms-ui-screens-skirmish-room-test)
  add_test(NAME kingdoms-ui-screens-skirmish-room-data COMMAND oa-kingdoms-ui-screens-skirmish-room-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-room-data)
  foreach(test IN ITEMS room dialogs)
    target_link_libraries(oa-kingdoms-ui-screens-skirmish-${test}-test PRIVATE oa-kingdoms-app)
  endforeach()
  add_executable(oa-kingdoms-ui-screens-skirmish-map-side-test tests/map_picker_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-skirmish-map-side-test PRIVATE
    oa-kingdoms-ui-screens-skirmish oa-data-limits oa-formats-tnt oa-test-support oa-test-game-data
    oa-options oa-kingdoms-ui-language)
  add_test(NAME kingdoms-ui-screens-skirmish-map-side
    COMMAND oa-kingdoms-ui-screens-skirmish-map-side-test)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-map-side)
  add_executable(oa-kingdoms-ui-screens-skirmish-preview-test tests/preview_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-skirmish-preview-test PRIVATE
    oa-kingdoms-ui-screens-skirmish oa-kingdoms-present-palette oa-data-limits oa-test-support
    oa-test-game-data oa-options)
  add_test(NAME kingdoms-ui-screens-skirmish-preview-data
    COMMAND oa-kingdoms-ui-screens-skirmish-preview-test)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-preview-data)
  add_executable(oa-kingdoms-ui-screens-skirmish-slider-test tests/slider_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-skirmish-slider-test PRIVATE
    oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-gui oa-kingdoms-app oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-skirmish-slider COMMAND oa-kingdoms-ui-screens-skirmish-slider-test)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(TARGET oa-game AND Python3_Interpreter_FOUND)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-menus
      ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-skirmish-menus)
      set_tests_properties(native-kingdoms-skirmish-menus PROPERTIES TIMEOUT 300)
    endif()
  endif()
endif()
