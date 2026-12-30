# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms menu and battle music.
oa_add_module_library(oa-kingdoms-audio-music src/music.cpp src/tracks.cpp
  PUBLIC oa::kingdoms::audio::sound oa-kingdoms-core-game oa-kingdoms-data-tdf
  PRIVATE oa-options oa-base-rand15 oa-kingdoms-data-defs-misc oa-audio oa::formats::hpi)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-audio-music tests/music_test.cpp
    PRIVATE oa-kingdoms-audio-music oa-test-support oa-options oa::formats::tdf)
  oa_add_module_test(kingdoms-audio-music-tracks tests/tracks_test.cpp
    PRIVATE oa-kingdoms-audio-music oa-test-support oa-options oa-audio oa-base-rand15
      oa::formats::hpi)
endif()
