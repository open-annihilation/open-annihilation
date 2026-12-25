# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms campaign, briefing and loading screens.
add_library(oa-kingdoms-ui-screens-campaign src/campaign.cpp src/briefing.cpp src/choice.cpp src/list.cpp src/loading.cpp)
add_library(oa::kingdoms::ui::screens_campaign ALIAS oa-kingdoms-ui-screens-campaign)
target_include_directories(oa-kingdoms-ui-screens-campaign PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-campaign
  PUBLIC oa-formats-gui oa-formats-hpi oa-kingdoms-ui-frontend
    oa-kingdoms-core-game oa-kingdoms-core-ui
    oa-kingdoms-ui-gui
  PRIVATE oa-kingdoms-ui-frontend-players oa-base-text oa-kingdoms-sim-core oa-kingdoms-ui-hud oa-kingdoms-ui-ingame-menus oa-kingdoms-data-campaign-runtime
    oa-kingdoms-data-languages oa-kingdoms-ui-language oa-formats-gaf oa-formats-ota oa-formats-tdf oa-kingdoms-data-campaign oa-data-campaign-file oa-platform-shims oa-options)
target_compile_features(oa-kingdoms-ui-screens-campaign PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-campaign-briefing-test tests/briefing_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-campaign-briefing-test PRIVATE
    oa-kingdoms-ui-screens-campaign oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-campaign-briefing COMMAND oa-kingdoms-ui-screens-campaign-briefing-test)

  add_executable(oa-kingdoms-ui-screens-campaign-choice-test tests/choice_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-campaign-choice-test PRIVATE
    oa-kingdoms-ui-screens-campaign oa-kingdoms-data-languages oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-campaign-choice-data COMMAND oa-kingdoms-ui-screens-campaign-choice-test)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-campaign-choice-data)

  add_executable(oa-kingdoms-ui-screens-campaign-loading-test tests/loading_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-campaign-loading-test PRIVATE
    oa-kingdoms-ui-screens-campaign oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-campaign-loading COMMAND oa-kingdoms-ui-screens-campaign-loading-test)

  add_executable(oa-kingdoms-ui-screens-campaign-test tests/campaign_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-campaign-test PRIVATE
    oa-kingdoms-ui-screens-campaign oa-kingdoms-ui-ingame-menus oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-campaign-data COMMAND oa-kingdoms-ui-screens-campaign-test)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-campaign-data)
endif()
