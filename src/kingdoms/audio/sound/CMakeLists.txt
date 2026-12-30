# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms sound. Opens the device, plays a sound at a map position, and
# publishes the device format, the startup wave and the view level.
oa_add_module_library(oa-kingdoms-audio-sound src/playback.cpp src/channels.cpp src/world.cpp
  PUBLIC oa::kingdoms::core::game oa::kingdoms::sim::map oa::kingdoms::core::unit oa::audio
    oa::kingdoms::core::ui oa::kingdoms::data::defs_sounds
  PRIVATE oa::sim::selection_shared oa::kingdoms::sim::visibility oa-options
    oa::kingdoms::sim::core oa::base::game_math)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-audio-sound tests/sound_test.cpp
    PRIVATE oa-kingdoms-audio-sound oa-test-support oa-options)
  oa_add_module_test(kingdoms-audio-sound-02 tests/playback_test.cpp
    PRIVATE oa-kingdoms-audio-sound oa-audio oa-test-support oa-options)
  oa_add_module_test(kingdoms-audio-sound-03 tests/channels_test.cpp
    PRIVATE oa-kingdoms-audio-sound oa-test-support oa-options)
  oa_add_module_test(kingdoms-audio-sound-04 tests/world_test.cpp
    PRIVATE oa-kingdoms-audio-sound oa-test-support oa-options)

  oa_add_module_test(kingdoms-audio-sound-alert tests/side-alert_test.cpp
    PRIVATE oa-kingdoms-audio-sound oa-kingdoms-data-defs-sides oa-formats-hpi oa-test-support
      oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-audio-sound-alert-data
    oa-kingdoms-audio-sound-alert-test --data)
endif()
