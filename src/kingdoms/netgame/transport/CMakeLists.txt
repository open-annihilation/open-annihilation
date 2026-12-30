# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms network transport.
oa_add_module_library(oa-kingdoms-netgame-transport src/condenser.cpp
  src/receive.cpp
  PUBLIC oa-kingdoms-core-game oa-netgame-transport oa-kingdoms-core-net
  PRIVATE oa-base-rand15 oa-kingdoms-netgame-records oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-netgame-transport tests/transport_test.cpp
    PRIVATE oa-kingdoms-netgame-transport oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-transport-01 tests/traffic_test.cpp
    PRIVATE oa-netgame-transport oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-transport-02 tests/condenser_test.cpp
    PRIVATE oa-kingdoms-netgame-transport oa-base-rand15 oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-transport-03 tests/receive_test.cpp
    PRIVATE oa-kingdoms-netgame-transport oa-kingdoms-core-net oa-base-rand15 oa-test-support
      oa-options)
  oa_add_module_test(kingdoms-netgame-transport-04 tests/session_test.cpp
    PRIVATE oa-kingdoms-netgame-transport oa-kingdoms-core-net oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-transport-05 tests/compress_test.cpp
    PRIVATE oa-kingdoms-netgame-transport oa-formats-sqsh oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-transport-06 tests/rates_and_buffers_test.cpp
    PRIVATE oa-kingdoms-netgame-transport oa-ui-traffic-readout oa-test-support oa-options)

  oa_add_module_test(kingdoms-netgame-transport-corpus tests/transport_corpus_test.cpp
    PRIVATE oa-kingdoms-netgame-transport oa-kingdoms-session-recording-test-capture oa-netgame
      oa-base-zstd oa-base-sha256 oa-test-game-data oa-test-support oa-options)
  oa_kingdoms_corpus_tests(kingdoms-netgame-transport-corpus)
  set_tests_properties(kingdoms-netgame-transport-corpus PROPERTIES TIMEOUT 120)
endif()
