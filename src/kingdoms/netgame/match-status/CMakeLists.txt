# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Seat status in a Kingdoms network match: the finish wait, the seat advance, and the speed and stall numbers.
add_library(oa-kingdoms-netgame-match-status src/net-match-01.cpp src/net-match-02.cpp)
add_library(oa::kingdoms::netgame::match_status ALIAS oa-kingdoms-netgame-match-status)
target_include_directories(oa-kingdoms-netgame-match-status PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-match-status
  PUBLIC oa::kingdoms::core::game oa::kingdoms::media::video oa::kingdoms::sim::ai
    oa::kingdoms::sim::combat oa::kingdoms::sim::core oa::kingdoms::sim::movement
    oa::kingdoms::sim::orders oa::kingdoms::sim::map oa::kingdoms::sim::visibility
    oa::netgame::transport
  PRIVATE oa-netgame-match-records oa-options)
target_compile_features(oa-kingdoms-netgame-match-status PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-unit-stream-test tests/unit_stream_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-unit-stream-test
    PRIVATE oa-kingdoms-netgame-match-status oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-unit-stream COMMAND oa-kingdoms-netgame-unit-stream-test)

  add_executable(oa-kingdoms-netgame-match-status-status-test tests/net-match-01_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-match-status-status-test
    PRIVATE oa-kingdoms-netgame-match-status oa-test-support oa-options
      oa::netgame::transport oa::kingdoms::core::net)
  add_test(NAME kingdoms-netgame-match-status COMMAND oa-kingdoms-netgame-match-status-status-test)

  add_executable(oa-kingdoms-netgame-match-status-reports-test tests/net-match-02_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-match-status-reports-test
    PRIVATE oa-kingdoms-netgame-match-status oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-match-status-reports
    COMMAND oa-kingdoms-netgame-match-status-reports-test)

  add_executable(oa-kingdoms-netgame-match-capture-test tests/match_capture_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-match-capture-test
    PRIVATE oa-kingdoms-netgame-match-status oa-kingdoms-netgame-records
      oa-kingdoms-session-recording oa-netgame oa-base-zstd oa-test-game-data oa-test-support
      oa-options)
  add_test(NAME kingdoms-netgame-match-capture
    COMMAND oa-kingdoms-netgame-match-capture-test)
  oa_kingdoms_corpus_tests(kingdoms-netgame-match-capture)
endif()
