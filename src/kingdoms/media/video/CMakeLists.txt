# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movies on the menus, at the end of a campaign, and on the load screen.
add_library(oa-kingdoms-media-video src/video-01.cpp)
add_library(oa::kingdoms::media::video ALIAS oa-kingdoms-media-video)
target_include_directories(oa-kingdoms-media-video PUBLIC include)
target_link_libraries(oa-kingdoms-media-video PRIVATE oa-options)
target_compile_features(oa-kingdoms-media-video PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-media-video-test tests/video-01_test.cpp)
  target_link_libraries(oa-kingdoms-media-video-test
    PRIVATE
      oa-kingdoms-media-video
      oa-test-support
      oa-options
      oa::formats::bink
      oa::kingdoms::core::ui)
  add_test(NAME kingdoms-media-video COMMAND oa-kingdoms-media-video-test)
endif()
