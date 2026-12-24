# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The dialogue an online extension shows over the War Room. An extension links
# this for oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp and not the screens.
add_library(oa-kingdoms-ui-screens-multiplayer-dialogue INTERFACE)
add_library(oa::kingdoms::ui::screens_multiplayer_dialogue ALIAS oa-kingdoms-ui-screens-multiplayer-dialogue)
target_include_directories(oa-kingdoms-ui-screens-multiplayer-dialogue INTERFACE include)
target_link_libraries(oa-kingdoms-ui-screens-multiplayer-dialogue INTERFACE oa-formats-gui oa-formats-hpi)
target_compile_features(oa-kingdoms-ui-screens-multiplayer-dialogue INTERFACE cxx_std_20)

# Kingdoms multiplayer setup screens.
add_library(oa-kingdoms-ui-screens-multiplayer src/multiplayer.cpp src/battle_panels.cpp src/dialogue_lists.cpp src/dialogue_text.cpp)
add_library(oa::kingdoms::ui::screens_multiplayer ALIAS oa-kingdoms-ui-screens-multiplayer)
target_include_directories(oa-kingdoms-ui-screens-multiplayer PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-multiplayer
  PUBLIC oa-formats-gui oa-formats-hpi oa-kingdoms-ui-ingame-menus oa-kingdoms-ui-frontend
    oa-kingdoms-netgame-lobby oa-kingdoms-present-surface oa-kingdoms-ui-multiplayer
  PRIVATE oa-base-text oa-kingdoms-data-languages oa-kingdoms-ui-gui oa-kingdoms-ui-language oa-kingdoms-ui-screens-skirmish oa-kingdoms-present-palette oa-netgame-http oa-netgame-recorder-commands oa-formats-url oa-kingdoms-ui-text oa-kingdoms-ui-console
    oa-platform-shims oa-ui-library oa-options oa-kingdoms-netgame-transport)
target_compile_features(oa-kingdoms-ui-screens-multiplayer PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-dialogue-text-test tests/dialogue_text_test.cpp)
  target_include_directories(oa-kingdoms-ui-dialogue-text-test PRIVATE src)
  target_link_libraries(oa-kingdoms-ui-dialogue-text-test PRIVATE oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-dialogue-text COMMAND oa-kingdoms-ui-dialogue-text-test)

  add_executable(oa-kingdoms-ui-screens-multiplayer-test tests/multiplayer_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-multiplayer-test PRIVATE oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-app oa-kingdoms-app-multiplayer-fixture oa-kingdoms-data-languages oa-kingdoms-ui-language oa-test-support oa-test-game-data oa-options)
  oa_copy_text_fonts(oa-kingdoms-ui-screens-multiplayer-test "$<TARGET_FILE_DIR:oa-kingdoms-ui-screens-multiplayer-test>")
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-ui-screens-multiplayer-test PRIVATE
      oa-app-shell-render-host oa-app-render-pattern)
  endif()
  add_test(NAME kingdoms-ui-screens-multiplayer COMMAND oa-kingdoms-ui-screens-multiplayer-test)
  add_test(NAME kingdoms-ui-screens-multiplayer-data COMMAND oa-kingdoms-ui-screens-multiplayer-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-multiplayer-data)
  oa_kingdoms_hosting_checks(kingdoms-ui-screens-multiplayer-data)
endif()
