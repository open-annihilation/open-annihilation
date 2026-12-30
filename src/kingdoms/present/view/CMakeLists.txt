# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-kingdoms-present-view
  include/oa/kingdoms/present/view.hpp
  include/oa/kingdoms/present/view/start_and_cursor.hpp
  include/oa/kingdoms/present/view/camera.hpp
  include/oa/kingdoms/present/view/projection.hpp
  src/camera.cpp
  src/projection.cpp
  src/start_and_cursor.cpp
  PUBLIC oa-present-drawing oa-kingdoms-core-game oa-base-geometry oa-kingdoms-data-defs-units
    oa-kingdoms-present-core oa-kingdoms-sim-core oa-kingdoms-sim-map oa-kingdoms-sim-scenario
    oa-kingdoms-sim-orders oa-kingdoms-sim-visibility oa-sim-sprite-animation oa-data-save-bank
    oa-kingdoms-sim-ai oa-kingdoms-media-video
  PRIVATE oa-options oa-base-bytes oa-base-game-math oa-base-rand15 oa-sim-selection-shared)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-view-01 tests/start_and_cursor_test.cpp
    PRIVATE oa-kingdoms-present-view oa-kingdoms-core-ui oa-boneyards-toolkit oa-test-support
      oa-options)
  oa_add_module_test(kingdoms-present-view-02 tests/camera_test.cpp
    PRIVATE oa-kingdoms-present-view oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-view-placement tests/placement_test.cpp
    PRIVATE oa-kingdoms-present-view oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-view-focus tests/focus_test.cpp
    PRIVATE oa-kingdoms-present-view oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-view-03 tests/projection_test.cpp
    PRIVATE oa-kingdoms-present-view oa-test-support oa-options oa-ui-services
      oa-kingdoms-ui-frontend)
endif()
