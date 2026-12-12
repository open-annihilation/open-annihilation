# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Sound effects and speech in Kingdoms. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-audio-sound src/sound.cpp)
add_library(oa::kingdoms::audio::sound ALIAS oa-kingdoms-audio-sound)
target_include_directories(oa-kingdoms-audio-sound PUBLIC include)
target_link_libraries(oa-kingdoms-audio-sound PRIVATE oa-options)
target_compile_features(oa-kingdoms-audio-sound PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-audio-sound-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-audio-sound-test PRIVATE oa-kingdoms-audio-sound oa-test-support oa-options)
  add_test(NAME kingdoms-audio-sound COMMAND oa-kingdoms-audio-sound-test)
endif()
