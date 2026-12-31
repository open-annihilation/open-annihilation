# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms network records: the lengths and phases a match accepts, and the
# routines that are not implemented yet.
oa_add_module_library(oa-kingdoms-netgame-records
  src/delivery.cpp
  src/directed_records.cpp
  src/map_tiles.cpp
  src/session_records.cpp
  src/setup_records.cpp
  src/status_records.cpp
  src/transfer_records.cpp
  src/unit_records.cpp
  PUBLIC oa::kingdoms::core::game oa::kingdoms::core::net oa::kingdoms::core::unit
    oa::netgame::transport oa::kingdoms::sim::script oa::kingdoms::sim::map
    oa::kingdoms::sim::movement oa::kingdoms::sim::combat oa::kingdoms::sim::core
    oa::kingdoms::sim::orders oa::netgame::match_records oa::kingdoms::sim::scenario
    oa::platform::shims oa::kingdoms::media::video oa-sim-speed-range
  PRIVATE oa::kingdoms::sim::visibility oa::formats::tdf oa::base::bytes oa::base::game_math
    oa::base::rand15 oa::base::text oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-netgame-records-map-tiles tests/map_tiles_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa::kingdoms::sim::features_placement
      oa::netgame::match_records oa::netgame::transport oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-records-setup tests/setup_records_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-records-session tests/session_records_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa-kingdoms-sim-combat oa-kingdoms-sim-movement
      oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-records-status tests/status_records_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-records-directed tests/directed_records_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-records-unit-records tests/unit_records_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-records-directories tests/directory_walk_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa::formats::hpi oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-records-transfers tests/transfer_records_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa::base::bytes oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-records-delivery tests/delivery_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa::base::bytes oa::base::rand15 oa-test-support oa-options)

  oa_add_module_test(kingdoms-netgame-records-codec tests/record_codec_test.cpp
    PRIVATE oa-kingdoms-netgame-records oa-kingdoms-netgame-match-status oa-netgame oa::base::zstd
      oa::formats::tnt oa::kingdoms::data::defs_units oa-kingdoms-session-recording-test-capture
      oa-test-game-data oa-test-support oa-options)
  oa_kingdoms_corpus_tests(kingdoms-netgame-records-codec)
  oa_kingdoms_game_data_tests(kingdoms-netgame-records-codec)
endif()
