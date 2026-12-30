# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# When the CD music plays: the events of a session and the mood of a match.
oa_add_module_library(oa-audio-music-session src/music_mood.cpp src/music_session.cpp
  PUBLIC oa-audio oa-core-types
  PRIVATE oa-options)

# What units say, and the start and end of the sound devices.
oa_add_module_library(oa-audio-unit-announcements src/sound_system.cpp src/unit_announcements.cpp
  PUBLIC oa-audio
  PRIVATE oa-data-defs-layout oa-formats-tdf oa-options)

if(BUILD_TESTING)
  oa_add_module_test(audio-speech-queue tests/speech_queue_test.cpp
    PRIVATE oa-audio-unit-announcements oa-audio-test-support)
  oa_add_module_test(audio-music-mood tests/music_mood_test.cpp
    PRIVATE oa-audio-music-session oa-audio-test-support)

  oa_add_module_test(audio-music-session tests/music_session_test.cpp
    PRIVATE oa-audio-music-session oa-audio-test-support oa-platform-shims oa-test-support)
  # The numbered MP3 files of the game folder OA_MOD_GAME_DIR names, with a
  # mod installed over it; skipped without it.
  add_test(NAME audio-music-session-mod-install COMMAND oa-audio-music-session-test --mod-install)
  set_tests_properties(audio-music-session-mod-install PROPERTIES SKIP_RETURN_CODE 77)
  if(DEFINED OA_MOD_GAME_DIR)
    set_tests_properties(audio-music-session-mod-install PROPERTIES
      ENVIRONMENT "OA_MOD_GAME_DIR=${OA_MOD_GAME_DIR}")
  endif()
endif()
