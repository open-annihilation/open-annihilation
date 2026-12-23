# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Drawing a Kingdoms battle in software. Each unit registers the routines
# that have no body yet. Engine code that already draws some of these
# pictures is not linked yet.
add_library(oa-kingdoms-present-core
  src/picture_plane.cpp
  src/polygon.cpp
  src/render-core-01.cpp
  src/render-core-02.cpp
  src/render-core-03.cpp
  src/render-core-04.cpp
  src/render-core-05.cpp
  src/render-core-06.cpp
  src/render-core-07.cpp
  src/render-core-08.cpp
  src/render-core-14.cpp
  src/render-core-15.cpp
  src/render-core-16.cpp
  src/render-core-17.cpp
  src/render-core-18.cpp
  src/render-core-19.cpp
  src/render-core-20.cpp
  src/render-core-21.cpp)
add_library(oa::kingdoms::present::core ALIAS oa-kingdoms-present-core)
target_include_directories(oa-kingdoms-present-core PUBLIC include)
target_link_libraries(oa-kingdoms-present-core
  PUBLIC oa-base-geometry oa-base-layout oa-present-drawing oa-kingdoms-core-ui oa-kingdoms-present-surface
         oa-kingdoms-present-blit
         oa-formats-jpeg oa-formats-png oa-data-save-bank oa-kingdoms-platform
         oa-kingdoms-core-combat oa-kingdoms-sim-core oa-kingdoms-sim-map oa-kingdoms-sim-script
  PUBLIC oa-formats-gaf oa-formats-gif
  PRIVATE oa-kingdoms-sim-features
  PRIVATE oa-present-model-pipeline
  PRIVATE oa-sim-sprite-animation
  PRIVATE oa-kingdoms-data-defs-misc
  PRIVATE oa-base-bytes oa-base-game-math oa::formats::palette_sets
  PRIVATE oa-options oa-base-text oa-kingdoms-present-palette oa-formats-hpi oa-platform-shims)
target_compile_features(oa-kingdoms-present-core PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-core-polygon-test tests/polygon_test.cpp)
  target_link_libraries(oa-kingdoms-present-core-polygon-test
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)
  add_test(NAME kingdoms-present-core-polygon COMMAND oa-kingdoms-present-core-polygon-test)

  add_executable(oa-kingdoms-present-core-test
  tests/core_test.cpp
  tests/render-core-01_test.cpp
  tests/render-core-02_test.cpp
  tests/render-core-03_test.cpp
  tests/render-core-04_test.cpp
  tests/render-core-05_test.cpp
  tests/render-core-06_test.cpp
  tests/render-core-07_test.cpp
  tests/render-core-08_test.cpp
  tests/render-core-14_test.cpp
  tests/render-core-15_test.cpp
  tests/render-core-16_test.cpp
  tests/render-core-17_test.cpp
  tests/render-core-18_test.cpp
  tests/render-core-19_test.cpp
  tests/render-core-20_test.cpp
  tests/render-core-21_test.cpp)
  target_link_libraries(oa-kingdoms-present-core-test
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options oa-base-geometry oa-base-bytes
            oa-kingdoms-present-palette
            oa::formats::jpeg oa::formats::palette_sets oa-formats-hpi oa-base-sha256 oa-platform-shims)
  add_test(NAME kingdoms-present-core COMMAND oa-kingdoms-present-core-test)
  # The pictures and surfaces drawn through the shared drawing code, against
  # the game's own results.
  add_executable(oa-kingdoms-present-core-plane-test tests/picture_plane_test.cpp)
  target_link_libraries(oa-kingdoms-present-core-plane-test
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)
  add_test(NAME kingdoms-present-core-plane COMMAND oa-kingdoms-present-core-plane-test)

  add_executable(oa-kingdoms-present-core-allocation-test tests/surface_allocation_test.cpp)
  target_link_libraries(oa-kingdoms-present-core-allocation-test
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)
  add_test(NAME kingdoms-present-core-allocation COMMAND oa-kingdoms-present-core-allocation-test)
  add_executable(oa-kingdoms-present-core-picture-surface-test tests/picture_surface_test.cpp)
  target_link_libraries(oa-kingdoms-present-core-picture-surface-test
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)
  add_test(NAME kingdoms-present-core-picture-surface
    COMMAND oa-kingdoms-present-core-picture-surface-test)
  add_executable(oa-kingdoms-present-core-picture-draw-test tests/picture_draw_test.cpp)
  target_link_libraries(oa-kingdoms-present-core-picture-draw-test
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)
  add_test(NAME kingdoms-present-core-picture-draw COMMAND oa-kingdoms-present-core-picture-draw-test)
endif()
