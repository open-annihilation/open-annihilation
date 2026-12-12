# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Music played in Kingdoms menus and battles. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-audio-music src/music.cpp)
add_library(oa::kingdoms::audio::music ALIAS oa-kingdoms-audio-music)
target_include_directories(oa-kingdoms-audio-music PUBLIC include)
target_link_libraries(oa-kingdoms-audio-music PRIVATE oa-options)
target_compile_features(oa-kingdoms-audio-music PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-audio-music-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-audio-music-test PRIVATE oa-kingdoms-audio-music oa-test-support oa-options)
  add_test(NAME kingdoms-audio-music COMMAND oa-kingdoms-audio-music-test)
endif()
