# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Surfaces, clips, rectangle copies, row-command sprites, sprite draws and a
# display's draw target, over the caller's records. The record type, the
# pixel and the tables a draw reads are the caller's.
add_library(oa-present-drawing INTERFACE)
add_library(oa::present::drawing ALIAS oa-present-drawing)
target_include_directories(oa-present-drawing INTERFACE include)
target_link_libraries(oa-present-drawing INTERFACE oa-base-bytes oa-base-geometry oa-base-text oa-present-scene)
target_compile_features(oa-present-drawing INTERFACE cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-present-contours-test tests/contours_test.cpp)
  target_link_libraries(oa-present-contours-test
    PRIVATE oa-present-world-renderer oa-kingdoms-ui-hud oa-kingdoms-ui-hud-contour-cases
    oa-test-support oa-options)
  add_test(NAME present-contours COMMAND oa-present-contours-test)

  add_executable(oa-present-drawing-test tests/drawing_test.cpp)
  target_link_libraries(oa-present-drawing-test
    PRIVATE oa-present-drawing oa-present oa-test-support oa-options)
  add_test(NAME present-drawing COMMAND oa-present-drawing-test)
  set_tests_properties(present-drawing PROPERTIES TIMEOUT 60)
endif()
