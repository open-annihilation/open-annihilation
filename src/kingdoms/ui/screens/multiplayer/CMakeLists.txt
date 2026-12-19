# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms multiplayer setup screens.
add_library(oa-kingdoms-ui-screens-multiplayer src/multiplayer.cpp src/recordings.cpp src/battle_panels.cpp)
add_library(oa::kingdoms::ui::screens_multiplayer ALIAS oa-kingdoms-ui-screens-multiplayer)
target_include_directories(oa-kingdoms-ui-screens-multiplayer PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-multiplayer
  PUBLIC oa-formats-gui oa-formats-hpi oa-kingdoms-ui-ingame-menus oa-kingdoms-ui-frontend
    oa-kingdoms-netgame-lobby oa-kingdoms-present-surface oa-kingdoms-ui-multiplayer
  PRIVATE oa-kingdoms-data-languages oa-kingdoms-ui-gui oa-kingdoms-present-blit oa-kingdoms-present-palette oa-netgame-http oa-formats-url oa-kingdoms-ui-text oa-kingdoms-ui-console
    oa-platform-shims oa-ui-kit oa-options oa-kingdoms-netgame-transport)
target_compile_features(oa-kingdoms-ui-screens-multiplayer PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-multiplayer-test tests/multiplayer_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-multiplayer-test PRIVATE oa-kingdoms-ui-screens-multiplayer
    oa-kingdoms-app oa-kingdoms-app-multiplayer-fixture oa-kingdoms-data-languages oa-test-support oa-test-game-data oa-options)
  oa_copy_text_fonts(oa-kingdoms-ui-screens-multiplayer-test "$<TARGET_FILE_DIR:oa-kingdoms-ui-screens-multiplayer-test>")
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-ui-screens-multiplayer-test PRIVATE
      oa-app-shell-render-host oa-app-render-pattern)
  endif()
  add_test(NAME kingdoms-ui-screens-multiplayer COMMAND oa-kingdoms-ui-screens-multiplayer-test)
  add_test(NAME kingdoms-ui-screens-multiplayer-data COMMAND oa-kingdoms-ui-screens-multiplayer-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-multiplayer-data)
endif()
