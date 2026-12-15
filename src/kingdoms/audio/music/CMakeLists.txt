# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms menu and battle music.
add_library(oa-kingdoms-audio-music src/music-01.cpp src/music-02.cpp)
add_library(oa::kingdoms::audio::music ALIAS oa-kingdoms-audio-music)
target_include_directories(oa-kingdoms-audio-music PUBLIC include)
target_link_libraries(oa-kingdoms-audio-music
  PUBLIC oa::kingdoms::audio::sound oa-kingdoms-core-game oa-kingdoms-data-tdf
  PRIVATE oa-options oa-base-rand15 oa-kingdoms-data-defs-misc oa-audio oa::formats::hpi)
target_compile_features(oa-kingdoms-audio-music PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-audio-music-test tests/music-01_test.cpp)
  target_link_libraries(oa-kingdoms-audio-music-test
    PRIVATE oa-kingdoms-audio-music oa-test-support oa-options oa::formats::tdf)
  add_test(NAME kingdoms-audio-music COMMAND oa-kingdoms-audio-music-test)

  add_executable(oa-kingdoms-audio-music-tracks-test tests/music-02_test.cpp)
  target_link_libraries(oa-kingdoms-audio-music-tracks-test
    PRIVATE oa-kingdoms-audio-music oa-test-support oa-options oa-audio oa-base-rand15 oa::formats::hpi)
  add_test(NAME kingdoms-audio-music-tracks COMMAND oa-kingdoms-audio-music-tracks-test)
endif()
