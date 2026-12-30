# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Campaign and map files: the campaign TDFs, the mission and map catalogues
# and the directory listings they come from.
oa_add_module_library(oa-data-campaign src/campaign_file.cpp src/map_catalog.cpp
  src/directory_list.cpp
  PUBLIC oa-formats-tdf oa-core-types oa-data-match-rules oa-options
  PRIVATE oa-base-text oa-data-defs oa-data-languages oa-data-map-pack oa-data-campaign-file
    oa-data-mission-table oa-data-mission-bind)
add_library(oa-data-campaign-assets src/campaign_assets.cpp)
add_library(oa::data::campaign_assets ALIAS oa-data-campaign-assets)
target_link_libraries(oa-data-campaign-assets PUBLIC oa-data-campaign PRIVATE oa-data-languages oa-formats-hpi)
if(BUILD_TESTING)
 oa_add_module_test(campaign-missing-path tests/missing_path_test.cpp
   PRIVATE oa-data-campaign oa-test-support)
 oa_add_module_test(campaign-file tests/campaign_file_test.cpp
   PRIVATE oa-data-campaign oa-data-campaign-assets oa-formats-hpi oa-test-game-data)
 # Every campaign and map of the installed game, through its store.
 oa_add_game_data_test(campaign-file-data oa-campaign-file-test --data)
 oa_add_module_test(map-catalog tests/map_catalog_test.cpp
   PRIVATE oa-data-campaign oa-data-campaign-assets oa-formats-hpi oa-test-game-data)
 oa_add_game_data_test(map-catalog-data oa-map-catalog-test --data)
endif()
