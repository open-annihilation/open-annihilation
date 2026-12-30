# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Seat status in a Kingdoms network match: the finish wait, the seat advance, and the speed and stall numbers.
oa_add_module_library(oa-kingdoms-netgame-match-status src/status.cpp src/reports.cpp
  PUBLIC oa::kingdoms::core::game oa::kingdoms::media::video oa::kingdoms::sim::ai
    oa::kingdoms::sim::combat oa::kingdoms::sim::core oa::kingdoms::sim::movement
    oa::kingdoms::sim::orders oa::kingdoms::sim::map oa::kingdoms::sim::visibility
    oa::netgame::transport
  PRIVATE oa-netgame-match-records oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-netgame-unit-stream tests/unit_stream_test.cpp
    PRIVATE oa-kingdoms-netgame-match-status oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-match-status tests/status_test.cpp
    PRIVATE oa-kingdoms-netgame-match-status oa-test-support oa-options oa::netgame::transport
      oa::kingdoms::core::net)
  oa_add_module_test(kingdoms-netgame-match-status-reports tests/reports_test.cpp
    PRIVATE oa-kingdoms-netgame-match-status oa-test-support oa-options)

  oa_add_module_test(kingdoms-netgame-match-capture tests/match_capture_test.cpp
    PRIVATE oa-kingdoms-netgame-match-status oa-kingdoms-netgame-records
      oa-kingdoms-session-recording-test-capture oa-netgame oa-base-zstd oa-test-game-data
      oa-test-support oa-options)
  oa_kingdoms_corpus_tests(kingdoms-netgame-match-capture)

  # The recorded games' unit states through the receive path a network match runs.
  oa_add_module_test(kingdoms-netgame-match-streams-data tests/match_streams_test.cpp
    PRIVATE oa-kingdoms-netgame-match-status oa-kingdoms-netgame-records
      oa-kingdoms-data-defs-units oa-kingdoms-ui-screens-skirmish oa-formats-tnt oa-formats-hpi
      oa-netgame oa-base-zstd oa-kingdoms-session-recording-test-capture oa-test-game-data
      oa-test-support oa-options)
  oa_kingdoms_corpus_tests(kingdoms-netgame-match-streams-data)
  oa_kingdoms_game_data_tests(kingdoms-netgame-match-streams-data)
endif()
