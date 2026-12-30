# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movies on the menus, at the end of a campaign, and on the load screen.
oa_add_module_library(oa-kingdoms-media-video src/software_clip.cpp src/player.cpp
  src/show.cpp src/display.cpp
  PUBLIC
    oa-formats-bink
    oa-formats-hpi
    oa-kingdoms-present-surface
    oa-kingdoms-core-game
    oa-kingdoms-core-ui
    oa-kingdoms-present-core
  PRIVATE
    oa-options
    oa-present-display-tables)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-media-video tests/player_test.cpp
    PRIVATE
      oa-kingdoms-media-video
      oa-media-movie-surface
      oa-formats-bink
      oa-test-support
      oa-options)
  oa_add_module_test(kingdoms-media-video-show tests/show_test.cpp
    PRIVATE oa-kingdoms-media-video oa-test-support oa-options)
  oa_add_module_test(kingdoms-media-video-display tests/display_test.cpp
    PRIVATE oa-kingdoms-media-video oa-test-support oa-options)

  oa_add_module_test(kingdoms-media-video-data tests/install_test.cpp
    PRIVATE
      oa-kingdoms-media-video
      oa-kingdoms-data-defs-sides
      oa-formats-hpi
      oa-test-support
      oa-test-game-data
      oa-options)
  oa_kingdoms_game_data_tests(kingdoms-media-video-data)
endif()
