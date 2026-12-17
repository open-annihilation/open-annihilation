# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms sound. Opens the device, plays a sound at a map position, and
# publishes the device format, the startup wave and the view level.
add_library(oa-kingdoms-audio-sound
  src/audio-01.cpp
  src/audio-02.cpp
  src/audio-03.cpp
  src/audio-04.cpp)
add_library(oa::kingdoms::audio::sound ALIAS oa-kingdoms-audio-sound)
target_include_directories(oa-kingdoms-audio-sound PUBLIC include)
target_link_libraries(oa-kingdoms-audio-sound
  PUBLIC oa::kingdoms::core::game oa::kingdoms::sim::map
  PUBLIC oa::kingdoms::core::unit oa::audio
  PRIVATE oa::sim::selection_shared
  PRIVATE oa::kingdoms::sim::visibility oa-options)
target_link_libraries(oa-kingdoms-audio-sound
  PUBLIC oa::kingdoms::core::ui oa::kingdoms::core::unit oa::kingdoms::data::defs_sounds
  PRIVATE oa::kingdoms::sim::core oa::base::game_math oa::formats::tdf)
target_compile_features(oa-kingdoms-audio-sound PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-audio-sound-test tests/sound_test.cpp)
  target_link_libraries(oa-kingdoms-audio-sound-test
    PRIVATE oa-kingdoms-audio-sound oa-test-support oa-options)
  add_test(NAME kingdoms-audio-sound COMMAND oa-kingdoms-audio-sound-test)

  add_executable(oa-kingdoms-audio-sound-01-test tests/audio-01_test.cpp)
  target_link_libraries(oa-kingdoms-audio-sound-01-test
    PRIVATE oa-kingdoms-audio-sound oa-test-support oa-options)
  add_test(NAME kingdoms-audio-sound-01 COMMAND oa-kingdoms-audio-sound-01-test)

  add_executable(oa-kingdoms-audio-sound-02-test tests/audio-02_test.cpp)
  target_link_libraries(oa-kingdoms-audio-sound-02-test
    PRIVATE oa-kingdoms-audio-sound oa-audio oa-test-support oa-options)
  add_test(NAME kingdoms-audio-sound-02 COMMAND oa-kingdoms-audio-sound-02-test)

  add_executable(oa-kingdoms-audio-sound-03-test tests/audio-03_test.cpp)
  target_link_libraries(oa-kingdoms-audio-sound-03-test
    PRIVATE oa-kingdoms-audio-sound oa-test-support oa-options)
  add_test(NAME kingdoms-audio-sound-03 COMMAND oa-kingdoms-audio-sound-03-test)

  add_executable(oa-kingdoms-audio-sound-04-test tests/audio-04_test.cpp)
  target_link_libraries(oa-kingdoms-audio-sound-04-test
    PRIVATE oa-kingdoms-audio-sound oa-test-support oa-options)
  add_test(NAME kingdoms-audio-sound-04 COMMAND oa-kingdoms-audio-sound-04-test)

  add_executable(oa-kingdoms-audio-sound-alert-test tests/side-alert_test.cpp)
  target_link_libraries(oa-kingdoms-audio-sound-alert-test
    PRIVATE oa-kingdoms-audio-sound oa-kingdoms-data-defs-sides oa-formats-hpi
            oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-audio-sound-alert COMMAND oa-kingdoms-audio-sound-alert-test)
  oa_add_kingdoms_game_data_test(kingdoms-audio-sound-alert-data
    oa-kingdoms-audio-sound-alert-test --data)
endif()
