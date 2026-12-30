# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The identity a Kingdoms network session publishes on the shared transport.
oa_add_module_library(oa-kingdoms-netgame-session src/session.cpp
  PUBLIC
    oa-netgame-transport
    oa-kingdoms-core-game
    oa-kingdoms-core-net
    oa-kingdoms-netgame-transport
  PRIVATE
    oa-options)

if(BUILD_TESTING)
  # Registered in this file, then marked as a corpus test. The corpus mark
  # alone does not name the program the test runs.
  oa_add_module_test(kingdoms-netgame-session-data tests/session_test.cpp
    PRIVATE oa-kingdoms-netgame-session oa-test-game-data oa-test-support oa-options)
  oa_kingdoms_corpus_tests(kingdoms-netgame-session-data)
endif()
