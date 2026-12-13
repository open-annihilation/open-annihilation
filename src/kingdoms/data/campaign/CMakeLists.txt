# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms campaign tables and the units a mission allows.
add_library(oa-kingdoms-data-campaign src/campaign.cpp)
add_library(oa::kingdoms::data::campaign ALIAS oa-kingdoms-data-campaign)
target_include_directories(oa-kingdoms-data-campaign PUBLIC include)
target_link_libraries(oa-kingdoms-data-campaign PUBLIC oa-formats-tdf oa-data-mission-table oa-options)
target_compile_features(oa-kingdoms-data-campaign PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-campaign-test tests/campaign_test.cpp)
  target_link_libraries(oa-kingdoms-data-campaign-test PRIVATE
    oa-kingdoms-data-campaign oa-test-support oa-options)
  add_test(NAME kingdoms-data-campaign COMMAND oa-kingdoms-data-campaign-test)

  add_executable(oa-kingdoms-data-campaign-install-test tests/campaign_install_test.cpp)
  target_link_libraries(oa-kingdoms-data-campaign-install-test PRIVATE
    oa-kingdoms-data-campaign oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(
    kingdoms-data-campaign-tables-data oa-kingdoms-data-campaign-install-test)
endif()
