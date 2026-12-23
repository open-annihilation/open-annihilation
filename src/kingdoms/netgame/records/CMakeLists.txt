# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms network records: the lengths and phases a match accepts, and the
# routines that are not implemented yet.
add_library(oa-kingdoms-netgame-records
  src/net-records-01.cpp
  src/net-records-02.cpp
  src/net-records-03.cpp
  src/net-records-04.cpp
  src/net-records-05.cpp
  src/net-records-06.cpp
  src/net-records-07.cpp
  src/net-records-08.cpp
  src/net-records-09.cpp
  src/net-records-10.cpp
  src/net-records-11.cpp)
add_library(oa::kingdoms::netgame::records ALIAS oa-kingdoms-netgame-records)
target_include_directories(oa-kingdoms-netgame-records PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-records
  PUBLIC oa::kingdoms::core::game oa::kingdoms::core::net oa::kingdoms::core::unit
    oa::netgame::transport oa::kingdoms::sim::script oa::kingdoms::sim::map
    oa::kingdoms::sim::movement oa::kingdoms::sim::combat
    oa::kingdoms::sim::core oa::kingdoms::sim::orders oa::netgame::match_records
    oa::kingdoms::sim::scenario oa::platform::shims oa::kingdoms::media::video
  PRIVATE oa::kingdoms::sim::visibility
    oa::formats::tdf oa::base::bytes oa::base::game_math oa::base::rand15 oa::base::text oa-options)
target_compile_features(oa-kingdoms-netgame-records PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-records-01-test tests/net-records-01_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-01-test
    PRIVATE oa-kingdoms-netgame-records oa::kingdoms::sim::features_placement
      oa::netgame::match_records oa::netgame::transport oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-map-tiles
    COMMAND oa-kingdoms-netgame-records-01-test)

  add_executable(oa-kingdoms-netgame-records-02-test tests/net-records-02_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-02-test
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-feature-rows
    COMMAND oa-kingdoms-netgame-records-02-test)

  add_executable(oa-kingdoms-netgame-records-03-test tests/net-records-03_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-03-test
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-lobby-lists
    COMMAND oa-kingdoms-netgame-records-03-test)

  add_executable(oa-kingdoms-netgame-records-04-test tests/net-records-04_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-04-test
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-setup
    COMMAND oa-kingdoms-netgame-records-04-test)

  add_executable(oa-kingdoms-netgame-records-05-test tests/net-records-05_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-05-test
    PRIVATE oa-kingdoms-netgame-records oa-kingdoms-sim-combat oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-session
    COMMAND oa-kingdoms-netgame-records-05-test)

  add_executable(oa-kingdoms-netgame-records-06-test tests/net-records-06_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-06-test
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-status
    COMMAND oa-kingdoms-netgame-records-06-test)

  add_executable(oa-kingdoms-netgame-records-07-test tests/net-records-07_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-07-test
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-directed
    COMMAND oa-kingdoms-netgame-records-07-test)

  add_executable(oa-kingdoms-netgame-records-08-test tests/net-records-08_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-08-test
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-unit-records
    COMMAND oa-kingdoms-netgame-records-08-test)

  add_executable(oa-kingdoms-netgame-records-09-test tests/net-records-09_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-09-test
    PRIVATE oa-kingdoms-netgame-records oa::formats::hpi oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-directories
    COMMAND oa-kingdoms-netgame-records-09-test)

  add_executable(oa-kingdoms-netgame-records-10-test tests/net-records-10_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-10-test PRIVATE
    oa-kingdoms-netgame-records oa::base::bytes oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-transfers
    COMMAND oa-kingdoms-netgame-records-10-test)

  add_executable(oa-kingdoms-netgame-records-11-test tests/net-records-11_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-11-test PRIVATE
    oa-kingdoms-netgame-records oa::base::bytes oa::base::rand15 oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-delivery
    COMMAND oa-kingdoms-netgame-records-11-test)

  add_executable(oa-kingdoms-netgame-records-codec-test tests/record_codec_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-codec-test
    PRIVATE oa-kingdoms-netgame-records oa-kingdoms-netgame-match-status oa-netgame
      oa::base::zstd oa::formats::tnt oa::kingdoms::data::defs_units oa-kingdoms-session-recording
      oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-codec
    COMMAND oa-kingdoms-netgame-records-codec-test)
  oa_kingdoms_corpus_tests(kingdoms-netgame-records-codec)
  oa_kingdoms_game_data_tests(kingdoms-netgame-records-codec)
endif()
