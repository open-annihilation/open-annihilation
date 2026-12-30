# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-ui-campaign briefing_text.cpp single_player.cpp campaign.cpp endgame.cpp
  screens.cpp
  PUBLIC oa-data-campaign oa-data-match-rules oa-core-types
  PRIVATE oa-base-text oa-base-game-math oa-data-defs oa-ui-screen-registry oa-ui-frontend-renderer
    oa-ui-frontend-state oa-ui-gui-layout oa-present-model oa-sim-simulation-state oa-options)
if(BUILD_TESTING)
  oa_add_module_test(ui-campaign tests/campaign_ui_test.cpp
    PRIVATE oa-base-text oa-ui-campaign oa-data-campaign-assets oa-data-defs oa-data-defs-assets
      oa-data-mod-profile oa-formats-hpi oa-test-game-data oa-options)
  # The campaign screens over the installed game's campaigns and briefings.
  oa_add_game_data_test(ui-campaign-data oa-ui-campaign-test --data)
  oa_add_module_test(ui-campaign-endgame tests/endgame_test.cpp
    PRIVATE oa-base-text oa-ui-campaign oa-ui-screen-registry oa-ui-frontend-renderer oa-options)
endif()
