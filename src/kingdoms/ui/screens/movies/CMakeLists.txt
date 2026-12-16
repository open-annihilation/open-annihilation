# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movie screens.
add_library(oa-kingdoms-ui-screens-movies src/movies.cpp)
add_library(oa::kingdoms::ui::screens_movies ALIAS oa-kingdoms-ui-screens-movies)
target_include_directories(oa-kingdoms-ui-screens-movies PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-movies
  PUBLIC oa-formats-bink oa-kingdoms-core-ui oa-kingdoms-media-video
    oa-kingdoms-present-surface oa-kingdoms-ui-frontend
  PRIVATE oa-options oa-formats-hpi oa-kingdoms-present-palette oa-media-movie-surface)
target_compile_features(oa-kingdoms-ui-screens-movies PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-movies-test tests/movies_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-movies-test PRIVATE
    oa-kingdoms-ui-screens-movies oa-test-support oa-options oa-test-game-data
    oa-formats-hpi oa-base-bytes oa-kingdoms-sim-scenario)
  add_test(NAME kingdoms-ui-screens-movies COMMAND oa-kingdoms-ui-screens-movies-test)
  add_test(NAME kingdoms-ui-screens-movies-data COMMAND oa-kingdoms-ui-screens-movies-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-movies-data)
endif()
