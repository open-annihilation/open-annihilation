# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A movie of a match's minimap: unit dots in their players' colours, flashes
# where units die, the match's clock, written as an animated PNG, and the
# same frames as a track of JSON lines.
oa_add_module_library(oa-present-minimap-movie src/minimap_movie.cpp
  PUBLIC oa-core-types oa-formats-apng
  PRIVATE oa-base-game-math oa-options)

if(BUILD_TESTING)
  oa_add_module_test(present-minimap-movie tests/minimap_movie_test.cpp
    PRIVATE oa-present-minimap-movie oa-formats-apng oa-core-types oa-test-support oa-options)
endif()
