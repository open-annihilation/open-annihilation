# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The live camera Total Annihilation and Kingdoms share, with the scene grid
# and the screen edges' scroll. It does not draw.
add_library(oa-present-live-camera src/live_camera.cpp src/unaligned_word.cpp src/edge_scroll.cpp)
add_library(oa::present::live_camera ALIAS oa-present-live-camera)
target_include_directories(oa-present-live-camera PUBLIC include)
target_link_libraries(oa-present-live-camera PRIVATE oa-options)
target_compile_features(oa-present-live-camera PUBLIC cxx_std_20)

if(BUILD_TESTING)
  # The projection cases already shipped with the camera. They build here so a
  # change to this module is still judged by them.
  add_executable(oa-present-live-camera-test
    src/live_camera.cpp
    src/unaligned_word.cpp
    tests/live_camera_test.cpp)
  target_include_directories(oa-present-live-camera-test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_link_libraries(oa-present-live-camera-test PRIVATE oa-test-support oa-options)
  target_compile_features(oa-present-live-camera-test PRIVATE cxx_std_20)
  add_test(NAME present-live-camera COMMAND oa-present-live-camera-test)
endif()
