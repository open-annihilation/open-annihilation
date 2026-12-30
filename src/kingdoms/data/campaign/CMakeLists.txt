# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms campaign tables and the units a mission allows.
oa_add_module_library(oa-kingdoms-data-campaign src/campaign.cpp
  PUBLIC oa-formats-tdf oa-data-mission-table oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-campaign tests/campaign_test.cpp
    PRIVATE oa-kingdoms-data-campaign oa-test-support oa-options)

  # Plain CMake, since tests/kingdoms names this program.
  add_executable(oa-kingdoms-data-campaign-install-test tests/campaign_install_test.cpp)
  target_link_libraries(oa-kingdoms-data-campaign-install-test PRIVATE
    oa-kingdoms-data-campaign oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(
    kingdoms-data-campaign-tables-data oa-kingdoms-data-campaign-install-test)
endif()
