# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movie screens.
oa_add_module_library(oa-kingdoms-ui-screens-movies src/movies.cpp
  PUBLIC oa-formats-bink oa-kingdoms-core-ui oa-kingdoms-media-video oa-kingdoms-present-surface
    oa-kingdoms-ui-frontend
  PRIVATE oa-options oa-formats-hpi oa-kingdoms-present-palette oa-media-movie-surface)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-screens-movies tests/movies_test.cpp
    PRIVATE oa-kingdoms-ui-screens-movies oa-test-support oa-options oa-test-game-data
      oa-formats-hpi oa-base-bytes oa-kingdoms-sim-scenario)
  add_test(NAME kingdoms-ui-screens-movies-data COMMAND oa-kingdoms-ui-screens-movies-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-movies-data)
endif()
