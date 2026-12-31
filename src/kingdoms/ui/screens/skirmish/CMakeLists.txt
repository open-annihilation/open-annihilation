# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Installed Kingdoms skirmish setup screens.
oa_add_module_library(oa-kingdoms-ui-screens-skirmish src/skirmish.cpp src/dialogs.cpp
  src/setup.cpp src/preview.cpp src/room.cpp src/room_controls.cpp src/seating.cpp src/slider.cpp
  PUBLIC oa-kingdoms-data-campaign-runtime oa-kingdoms-platform oa-kingdoms-core-game
    oa-formats-gui oa-formats-hpi oa-formats-tnt oa-kingdoms-present-surface
    oa-kingdoms-present-terrain oa-kingdoms-ui-gui oa-ui-brain-picker
  PRIVATE oa-options oa-platform-shims oa-kingdoms-netgame-lobby oa-kingdoms-sim-core
    oa-kingdoms-data-tdf oa-kingdoms-ui-frontend oa-kingdoms-ui-frontend-players
    oa-kingdoms-ui-multiplayer oa-kingdoms-data-defs-sides oa-kingdoms-data-languages
    oa-kingdoms-ui-language oa-kingdoms-sim-ai oa-base-text oa-kingdoms-present-blit oa-formats-tdf
    oa-formats-ota oa-kingdoms-present-palette oa-data-limits oa-kingdoms-ui-screens-campaign
    oa-kingdoms-ui-text oa-ui-team-rules)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-screens-skirmish-data tests/skirmish_test.cpp
    PRIVATE oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-gui oa-kingdoms-data-languages
      oa-test-support oa-test-game-data oa-options)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-data)
  oa_add_module_test(kingdoms-ui-screens-skirmish-dialogs tests/dialogs_test.cpp
    PRIVATE oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-gui oa-test-support oa-test-game-data
      oa-options)
  add_test(NAME kingdoms-ui-screens-skirmish-dialogs-data COMMAND oa-kingdoms-ui-screens-skirmish-dialogs-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-dialogs-data)
  oa_add_module_test(kingdoms-ui-screens-skirmish-room tests/room_test.cpp
    PRIVATE oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-gui oa-kingdoms-sim-core
      oa-kingdoms-core-net oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-ui-screens-skirmish-room-data COMMAND oa-kingdoms-ui-screens-skirmish-room-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-room-data)
  foreach(test IN ITEMS room dialogs)
    target_link_libraries(oa-kingdoms-ui-screens-skirmish-${test}-test PRIVATE oa-kingdoms-app)
  endforeach()
  oa_add_module_test(kingdoms-ui-screens-skirmish-map-side tests/map_picker_test.cpp
    PRIVATE oa-kingdoms-ui-screens-skirmish oa-data-limits oa-formats-tnt oa-test-support
      oa-test-game-data oa-options oa-kingdoms-ui-language)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-map-side)
  oa_add_module_test(kingdoms-ui-screens-skirmish-preview-data tests/preview_test.cpp
    PRIVATE oa-kingdoms-ui-screens-skirmish oa-kingdoms-present-palette oa-data-limits
      oa-test-support oa-test-game-data oa-options)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-skirmish-preview-data)
  oa_add_module_test(kingdoms-ui-screens-skirmish-slider tests/slider_test.cpp
    PRIVATE oa-kingdoms-ui-screens-skirmish oa-kingdoms-ui-gui oa-kingdoms-app oa-test-support
      oa-options)
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(TARGET oa-game AND Python3_Interpreter_FOUND)
    oa_add_kingdoms_native_check(native-kingdoms-skirmish-menus
      ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_skirmish.py" $<TARGET_FILE:oa-game>)
    if(TEST native-kingdoms-skirmish-menus)
      set_tests_properties(native-kingdoms-skirmish-menus PROPERTIES TIMEOUT 300)
    endif()
  endif()
endif()
