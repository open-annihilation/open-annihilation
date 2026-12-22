# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Reads a recorded Kingdoms game: the engine's own file, a relay log or a rig capture.
add_library(oa-kingdoms-session-recording src/recording.cpp src/game_file.cpp)
add_library(oa::kingdoms::session::recording ALIAS oa-kingdoms-session-recording)
target_include_directories(oa-kingdoms-session-recording PUBLIC include)
target_link_libraries(oa-kingdoms-session-recording
  PUBLIC oa-kingdoms-netgame-transport oa-kingdoms-netgame-records oa-base-zstd
  PRIVATE oa-base-bytes oa-formats-hpi oa-formats-tdf oa-kingdoms-data-defs-units
    oa-kingdoms-sim-core oa-kingdoms-sim-map oa-netgame-match-records oa-platform-shims oa-options)
target_compile_features(oa-kingdoms-session-recording PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-session-recording-test tests/recording_test.cpp)
  target_link_libraries(oa-kingdoms-session-recording-test
    PRIVATE oa-kingdoms-session-recording oa-kingdoms-session-recorder-test-relay oa-base-sha256
      oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-session-recording COMMAND oa-kingdoms-session-recording-test)
  oa_kingdoms_game_data_tests(kingdoms-session-recording)
  oa_kingdoms_corpus_tests(kingdoms-session-recording)
  set_tests_properties(kingdoms-session-recording PROPERTIES TIMEOUT 180)
endif()
