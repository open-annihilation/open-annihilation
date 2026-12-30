# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The battle desktop, the panels drawn over it, and the playback menu.
oa_add_module_library(oa-kingdoms-ui-screens-hud src/hud.cpp
  PUBLIC oa-formats-gui
  PRIVATE oa-kingdoms-ui-gui)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-screens-hud tests/navigation_test.cpp
    PRIVATE oa-kingdoms-ui-screens-hud oa-kingdoms-ui-screens-ingame-menus oa-formats-hpi
      oa-formats-json oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-hud-data COMMAND oa-kingdoms-ui-screens-hud-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-hud-data)
endif()
