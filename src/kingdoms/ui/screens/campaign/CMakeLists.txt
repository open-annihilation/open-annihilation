# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms campaign, briefing and loading screens.
oa_add_module_library(oa-kingdoms-ui-screens-campaign src/campaign.cpp src/briefing.cpp
  src/choice.cpp src/list.cpp src/loading.cpp
  PUBLIC oa-formats-gui oa-formats-hpi oa-kingdoms-ui-frontend oa-kingdoms-core-game
    oa-kingdoms-core-ui oa-kingdoms-ui-gui
  PRIVATE oa-kingdoms-ui-frontend-players oa-base-text oa-kingdoms-sim-core oa-kingdoms-ui-hud
    oa-kingdoms-ui-ingame-menus oa-kingdoms-data-campaign-runtime oa-kingdoms-data-languages
    oa-kingdoms-ui-language oa-formats-gaf oa-formats-ota oa-formats-tdf oa-kingdoms-data-campaign
    oa-data-campaign-file oa-platform-shims oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-screens-campaign-briefing tests/briefing_test.cpp
    PRIVATE oa-kingdoms-ui-screens-campaign oa-test-support oa-options)

  oa_add_module_test(kingdoms-ui-screens-campaign-choice-data tests/choice_test.cpp
    PRIVATE oa-kingdoms-ui-screens-campaign oa-kingdoms-data-languages oa-test-game-data
      oa-test-support oa-options)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-campaign-choice-data)

  oa_add_module_test(kingdoms-ui-screens-campaign-loading tests/loading_test.cpp
    PRIVATE oa-kingdoms-ui-screens-campaign oa-test-support oa-options)

  oa_add_module_test(kingdoms-ui-screens-campaign-data tests/campaign_test.cpp
    PRIVATE oa-kingdoms-ui-screens-campaign oa-kingdoms-ui-ingame-menus oa-test-game-data
      oa-test-support oa-options)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-campaign-data)
endif()
