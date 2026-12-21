# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

file(GLOB oa_present_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
add_library(oa-present ${oa_present_sources})
add_library(oa::present ALIAS oa-present)
target_include_directories(oa-present PUBLIC include)
target_link_libraries(oa-present PUBLIC oa-core-types PRIVATE oa-options oa-base-game-math oa-base-bytes oa-base-text
  oa-base-threads oa-ui-glyph-raster)
target_compile_features(oa-present PUBLIC cxx_std_20)

# This game's in-game movie. The shared play loop stays in
# oa-media-movie-surface; this library holds the record, the presenter and
# the eight entry points, and it is the one that links the presenter.
add_library(oa-present-movie src/movie/movie_surface.cpp)
add_library(oa::present::movie ALIAS oa-present-movie)
target_include_directories(oa-present-movie PUBLIC include)
target_link_libraries(oa-present-movie PUBLIC oa-present oa-media-movie-surface PRIVATE oa-options)
target_compile_features(oa-present-movie PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-present-surface-c-test tests/surface_c_test.c)
  set_target_properties(oa-present-surface-c-test PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  target_link_libraries(oa-present-surface-c-test PRIVATE oa-present oa-options)
  add_test(NAME present-surface-c COMMAND oa-present-surface-c-test)
  file(GLOB oa_present_tests CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*_test.cpp")
  # Register these checks by name so a focused build can select them.
  list(REMOVE_ITEM oa_present_tests
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/blit_test.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/game_text_test.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/picture_captions_test.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/span_sample_test.cpp")
  add_executable(oa-present-blit-test tests/blit_test.cpp)
  target_link_libraries(oa-present-blit-test PRIVATE oa-present oa-options)
  add_test(NAME present-blit COMMAND oa-present-blit-test)
  add_executable(oa-present-span-sample-test tests/span_sample_test.cpp)
  target_link_libraries(oa-present-span-sample-test PRIVATE oa-present oa-present-model oa-options)
  add_test(NAME present-span-sample COMMAND oa-present-span-sample-test)
  add_executable(oa-present-game-text-test tests/game_text_test.cpp)
  target_link_libraries(oa-present-game-text-test PRIVATE oa-present oa-options oa-test-support)
  add_test(NAME present-game-text COMMAND oa-present-game-text-test)
  add_executable(oa-present-picture-captions-test tests/picture_captions_test.cpp)
  target_link_libraries(oa-present-picture-captions-test PRIVATE oa-present oa-options oa-test-support)
  add_test(NAME present-picture-captions COMMAND oa-present-picture-captions-test)
  set_tests_properties(present-blit present-game-text present-picture-captions present-span-sample PROPERTIES TIMEOUT 120)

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
  # The installed game's GAF files (compared with the GAF reader), palette
  # tables and PCX images.
  foreach(test_case IN ITEMS gaf-sprites palette-tables pcx)
    target_link_libraries(oa-present-${test_case}-test PRIVATE oa-formats-hpi oa-test-game-data)
    oa_add_game_data_test(present-${test_case}-data oa-present-${test_case}-test --data)
    set_tests_properties(present-${test_case}-data PROPERTIES TIMEOUT 300)
  endforeach()
  target_link_libraries(oa-present-movie-surface-test PRIVATE oa-present-movie)
  target_link_libraries(oa-present-movie-palette-test PRIVATE oa-present-movie)
endif()

add_subdirectory(colour-vision)
add_subdirectory(display-tables)
add_subdirectory(drawing)
add_subdirectory(effects-shared)
add_subdirectory(shader-packs)
add_subdirectory(materials)
add_subdirectory(model)
add_subdirectory(model-binding)
add_subdirectory(model-pipeline)
add_subdirectory(live-camera)
add_subdirectory(output)
add_subdirectory(renderer)
add_subdirectory(scene)
target_link_libraries(oa-present PRIVATE oa-present-display-tables oa-present-model-pipeline)
target_link_libraries(oa-present PUBLIC oa-present-drawing)
# scene_grid.hpp includes the live camera's.
target_link_libraries(oa-present PUBLIC oa-present-live-camera)
