# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A movie of a match's minimap: unit dots in their players' colours, flashes
# where units die, the match's clock, written as an animated PNG, and the
# same frames as a track of JSON lines.
add_library(oa-present-minimap-movie src/minimap_movie.cpp)
add_library(oa::present::minimap_movie ALIAS oa-present-minimap-movie)
target_include_directories(oa-present-minimap-movie PUBLIC include)
target_compile_features(oa-present-minimap-movie PUBLIC cxx_std_20)
target_link_libraries(oa-present-minimap-movie PRIVATE oa-base-game-math)
target_link_libraries(oa-present-minimap-movie PUBLIC oa-core-types oa-formats-apng
  PRIVATE oa-options)

if(BUILD_TESTING)
  add_executable(oa-present-minimap-movie-test tests/minimap_movie_test.cpp)
  target_link_libraries(oa-present-minimap-movie-test PRIVATE oa-present-minimap-movie
    oa-formats-apng oa-core-types oa-test-support oa-options)
  add_test(NAME present-minimap-movie COMMAND oa-present-minimap-movie-test)
endif()
