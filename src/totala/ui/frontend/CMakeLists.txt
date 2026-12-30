# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Options, in-game menus and load/save dialogs.
oa_add_module_library(oa-ui-frontend options.cpp ingame_menu.cpp savegame_dialogs.cpp main_menu.cpp
  single_player_menu.cpp end_mission.cpp resource_palette.cpp
  PUBLIC oa-ui-frontend-state oa-ui-gui-layout oa-present oa-present-world-renderer oa-ui-campaign
    oa-data-campaign oa-data-match-rules
  PRIVATE oa-base-text oa-base-game-math oa-data-languages oa-data-persist oa-data-saves oa-options
    oa-ui-gui-input)
# The main menu's version label names this build. The label is empty for a
# release and names a development build ("dev").
target_compile_definitions(oa-ui-frontend PRIVATE
  "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
  "OA_ENGINE_VERSION_LABEL=\"${OA_VERSION_LABEL}\"")

if(BUILD_TESTING)
  oa_add_module_test(ui-frontend-options tests/options_test.cpp tests/ingame_menu_test.cpp
    tests/savegame_dialogs_test.cpp tests/savegame_campaign_test.cpp tests/main_menu_test.cpp
    tests/end_mission_test.cpp tests/single_player_menu_test.cpp tests/resource_palette_test.cpp
    tests/test_main.cpp
    PRIVATE oa-base-text oa-ui-frontend oa-data-persist oa-data-campaign-assets oa-data-languages
      oa-formats-hpi oa-platform-display-modes oa-test-game-data oa-test-support oa-options)
  # The panels over the installed game's GUI and campaign files.
  oa_add_game_data_test(ui-frontend-options-data oa-ui-frontend-options-test --data)
endif()

