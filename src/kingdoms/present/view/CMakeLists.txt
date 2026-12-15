# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-kingdoms-present-view
  include/oa/kingdoms/present/view.hpp
  include/oa/kingdoms/present/view/start_and_cursor.hpp
  include/oa/kingdoms/present/view/camera.hpp
  include/oa/kingdoms/present/view/projection.hpp
  src/render-view-01.cpp
  src/render-view-02.cpp
  src/render-view-03.cpp)
add_library(oa::kingdoms::present::view ALIAS oa-kingdoms-present-view)
target_include_directories(oa-kingdoms-present-view PUBLIC include)
target_link_libraries(oa-kingdoms-present-view
  PUBLIC oa-kingdoms-core-game oa-base-geometry oa-kingdoms-data-defs-units
         oa-kingdoms-present-core oa-kingdoms-sim-core oa-kingdoms-sim-map
         oa-kingdoms-sim-orders oa-kingdoms-sim-visibility oa-sim-sprite-animation
         oa-data-save-bank oa-kingdoms-sim-ai oa-kingdoms-media-video
  PRIVATE oa-options oa-base-bytes)
target_compile_features(oa-kingdoms-present-view PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-view-test tests/view_test.cpp)
  target_link_libraries(oa-kingdoms-present-view-test
    PRIVATE oa-kingdoms-present-view oa-test-support oa-options)
  add_test(NAME kingdoms-present-view COMMAND oa-kingdoms-present-view-test)
  add_executable(oa-kingdoms-present-view-01-test tests/render-view-01_test.cpp)
  target_link_libraries(oa-kingdoms-present-view-01-test
    PRIVATE oa-kingdoms-present-view oa-kingdoms-core-ui oa-boneyards-toolkit oa-test-support oa-options)
  add_test(NAME kingdoms-present-view-01 COMMAND oa-kingdoms-present-view-01-test)
  add_executable(oa-kingdoms-present-view-02-test tests/render-view-02_test.cpp)
  target_link_libraries(oa-kingdoms-present-view-02-test
    PRIVATE oa-kingdoms-present-view oa-test-support oa-options)
  add_test(NAME kingdoms-present-view-02 COMMAND oa-kingdoms-present-view-02-test)
  add_executable(oa-kingdoms-present-view-03-test tests/render-view-03_test.cpp)
  target_link_libraries(oa-kingdoms-present-view-03-test
    PRIVATE oa-kingdoms-present-view oa-test-support oa-options oa-ui-services
            oa-kingdoms-ui-frontend)
  add_test(NAME kingdoms-present-view-03 COMMAND oa-kingdoms-present-view-03-test)
endif()
