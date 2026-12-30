# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

file(GLOB oa_present_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
oa_add_module_library(oa-present ${oa_present_sources}
  PUBLIC oa-core-types oa-present-game-text oa-present-pcx oa-present-surface oa-present-drawing
  PRIVATE oa-options oa-base-game-math oa-formats-gaf oa-present-display-tables
    oa-present-model-pipeline)

# This game's in-game movie. The shared play loop stays in
# oa-media-movie-surface; this library holds the record, the presenter and
# the eight entry points, and it is the one that links the presenter.
oa_add_module_library(oa-present-movie src/movie/movie_surface.cpp
  PUBLIC oa-present oa-media-movie-surface
  PRIVATE oa-options)

if(BUILD_TESTING)
  file(GLOB oa_present_tests CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*_test.cpp")
  # Register these checks by name so a focused build can select them.
  list(REMOVE_ITEM oa_present_tests
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/blit_test.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/span_sample_test.cpp")
  oa_add_module_test(present-blit tests/blit_test.cpp PRIVATE oa-present oa-options)
  oa_add_module_test(present-span-sample tests/span_sample_test.cpp
    PRIVATE oa-present oa-present-model oa-options)
  set_tests_properties(present-blit present-span-sample PROPERTIES TIMEOUT 120)

  foreach(test_source IN LISTS oa_present_tests)
    # tests/<case>_test.cpp builds oa-present-<case>-test, run as
    # present-<case>.
    get_filename_component(test_name "${test_source}" NAME_WE)
    string(REGEX REPLACE "_test$" "" test_case "${test_name}")
    string(REPLACE "_" "-" test_case "${test_case}")
    add_executable(oa-present-${test_case}-test "${test_source}")
    target_link_libraries(oa-present-${test_case}-test PRIVATE oa-present oa-options)
    add_test(NAME present-${test_case} COMMAND oa-present-${test_case}-test)
    set_tests_properties(present-${test_case} PROPERTIES TIMEOUT 120)
  endforeach()
  target_link_libraries(oa-present-gaf-sprites-test PRIVATE oa-formats-gaf)
  target_link_libraries(oa-present-font-raster-test PRIVATE oa-test-support)
  target_link_libraries(oa-present-typed-text-test PRIVATE oa-test-support)
  # The installed game's GAF files (compared with the GAF reader) and palette
  # tables.
  foreach(test_case IN ITEMS gaf-sprites palette-tables)
    target_link_libraries(oa-present-${test_case}-test PRIVATE oa-formats-hpi oa-test-game-data)
    oa_add_game_data_test(present-${test_case}-data oa-present-${test_case}-test --data)
    set_tests_properties(present-${test_case}-data PROPERTIES TIMEOUT 300)
  endforeach()
  target_link_libraries(oa-present-movie-surface-test PRIVATE oa-present-movie)
  target_link_libraries(oa-present-movie-palette-test PRIVATE oa-present-movie)
endif()

# scene_grid.hpp includes the live camera's.
target_link_libraries(oa-present PUBLIC oa-present-live-camera)
