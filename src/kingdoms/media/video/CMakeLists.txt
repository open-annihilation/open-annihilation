# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movies on the menus, at the end of a campaign, and on the load screen.
add_library(oa-kingdoms-media-video src/video-01.cpp src/video-02.cpp)
target_sources(oa-kingdoms-media-video PRIVATE src/video-03.cpp)
add_library(oa::kingdoms::media::video ALIAS oa-kingdoms-media-video)
target_include_directories(oa-kingdoms-media-video PUBLIC include)
target_link_libraries(oa-kingdoms-media-video
  PUBLIC
    oa-kingdoms-core-game
    oa-kingdoms-core-ui
    oa-kingdoms-present-core
  PRIVATE
    oa-base-game-math
    oa-options
    oa-present-display-tables)
target_compile_features(oa-kingdoms-media-video PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-media-video-test tests/video-01_test.cpp)
  target_link_libraries(oa-kingdoms-media-video-test
    PRIVATE
      oa-kingdoms-media-video
      oa-media-movie-surface
      oa-formats-bink
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-media-video COMMAND oa-kingdoms-media-video-test)

  add_executable(oa-kingdoms-media-video-show tests/video-02_test.cpp)
  target_link_libraries(oa-kingdoms-media-video-show
    PRIVATE
      oa-kingdoms-media-video
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-media-video-show COMMAND oa-kingdoms-media-video-show)

  add_executable(oa-kingdoms-media-video-display tests/video-03_test.cpp)
  target_link_libraries(oa-kingdoms-media-video-display PRIVATE
    oa-kingdoms-media-video oa-kingdoms-ui-frontend-movie oa-test-support oa-options)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Observe the renderer returning each saved surface before the next release.
    target_link_options(oa-kingdoms-media-video-display PRIVATE "LINKER:--wrap=free")
    target_compile_definitions(oa-kingdoms-media-video-display PRIVATE OA_VIDEO_CHECK_FREE)
  endif()
  add_test(NAME kingdoms-media-video-display COMMAND oa-kingdoms-media-video-display)

  add_executable(oa-kingdoms-media-video-install-test tests/install_test.cpp)
  target_link_libraries(oa-kingdoms-media-video-install-test
    PRIVATE
      oa-kingdoms-media-video
      oa-kingdoms-data-defs-sides
      oa-formats-hpi
      oa-test-support
      oa-test-game-data
      oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-media-video-data
    oa-kingdoms-media-video-install-test)
endif()
