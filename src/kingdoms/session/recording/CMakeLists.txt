# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Reads a recorded Kingdoms game: the engine's own file or a relay log.
oa_add_module_library(oa-kingdoms-session-recording src/recording.cpp src/game_file.cpp
  PUBLIC oa-kingdoms-netgame-transport oa-kingdoms-netgame-records oa-base-zstd
  PRIVATE oa-base-bytes oa-base-threads oa-formats-hpi oa-formats-tdf oa-kingdoms-data-defs-units
    oa-kingdoms-sim-core oa-kingdoms-sim-map oa-netgame-match-records oa-platform-shims oa-options)

if(BUILD_TESTING)
  # The packet captures the tests read, and the program that makes one into a recording.
  add_library(oa-kingdoms-session-recording-test-capture INTERFACE)
  add_library(oa::kingdoms::session::recording_test_capture ALIAS
    oa-kingdoms-session-recording-test-capture)
  target_include_directories(oa-kingdoms-session-recording-test-capture INTERFACE tests)
  target_link_libraries(oa-kingdoms-session-recording-test-capture INTERFACE
    oa-kingdoms-session-recording oa-test-support)
  add_executable(oa-kingdoms-capture-to-recording tests/capture_to_recording.cpp)
  target_link_libraries(oa-kingdoms-capture-to-recording
    PRIVATE oa-kingdoms-session-recording-test-capture oa-options)

  oa_add_module_test(kingdoms-session-recording tests/recording_test.cpp
    PRIVATE oa-kingdoms-session-recording-test-capture oa-kingdoms-session-recorder-test-relay
      oa-base-sha256 oa-test-game-data oa-test-support oa-options)
  oa_kingdoms_game_data_tests(kingdoms-session-recording)
  oa_kingdoms_corpus_tests(kingdoms-session-recording)
  set_tests_properties(kingdoms-session-recording PROPERTIES TIMEOUT 180)
endif()
