# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Menus opened during a Kingdoms battle.
oa_add_module_library(oa-kingdoms-ui-ingame-menus src/battle_menus.cpp
  src/menu_actions.cpp src/leaderboard.cpp src/alliances.cpp
  PUBLIC oa-kingdoms-ui-frontend oa-kingdoms-ui-gui oa-kingdoms-data-persist oa-data-save-bank
    oa-kingdoms-present-core oa-kingdoms-ui-console oa-kingdoms-netgame-records
  PRIVATE oa-options oa-base-bytes)

if(BUILD_TESTING)
  add_library(oa-kingdoms-ui-ingame-menus-fixture INTERFACE)
  add_library(oa::kingdoms::ui::ingame_menus_fixture ALIAS oa-kingdoms-ui-ingame-menus-fixture)
  target_include_directories(oa-kingdoms-ui-ingame-menus-fixture INTERFACE tests)
  target_link_libraries(oa-kingdoms-ui-ingame-menus-fixture INTERFACE
    oa-kingdoms-ui-ingame-menus oa-test-support)

  oa_add_module_test(kingdoms-ui-ingame-menus tests/battle_menus_test.cpp
    PRIVATE oa-kingdoms-ui-ingame-menus-fixture oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-ingame-menus-02 tests/menu_actions_test.cpp
    PRIVATE oa-kingdoms-ui-ingame-menus oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-ingame-menus-leaderboard tests/leaderboard_test.cpp
    PRIVATE oa-kingdoms-ui-ingame-menus oa-test-support)
endif()
