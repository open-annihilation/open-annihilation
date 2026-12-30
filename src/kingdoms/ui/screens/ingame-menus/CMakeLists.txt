# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms menu screens opened during a battle.
oa_add_module_library(oa-kingdoms-ui-screens-ingame-menus src/ingame_menus.cpp
  PUBLIC oa-kingdoms-ui-ingame-menus oa-kingdoms-ui-screens-loadsave
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-screens-ingame-menus tests/navigation_test.cpp
    PRIVATE oa-kingdoms-ui-screens-ingame-menus oa-kingdoms-app oa-ui-settings oa-test-support
      oa-kingdoms-core-game oa-kingdoms-core-ui oa-kingdoms-ui-ingame-menus-fixture
      oa-kingdoms-ui-screens-loadsave-test-bank oa-test-game-data oa-options)
  if(OA_BUILD_PLATFORM)
    target_link_libraries(oa-kingdoms-ui-screens-ingame-menus-test PRIVATE
      oa-app-shell-render-host oa-app-render-pattern)
    # The OA screens its journeys open draw in the bundled fonts.
    oa_copy_text_fonts(oa-kingdoms-ui-screens-ingame-menus-test
      "$<TARGET_FILE_DIR:oa-kingdoms-ui-screens-ingame-menus-test>")
  endif()
  add_test(NAME kingdoms-ui-screens-ingame-menus-data COMMAND oa-kingdoms-ui-screens-ingame-menus-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-ingame-menus-data)
endif()
