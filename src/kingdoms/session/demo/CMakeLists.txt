# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Watching a recorded Kingdoms game: its seats, and its records tick by tick.
oa_add_module_library(oa-kingdoms-session-demo src/demo.cpp
  PUBLIC oa-kingdoms-netgame-lobby oa-kingdoms-session-recording
  PRIVATE oa-kingdoms-netgame-records oa-base-text oa-data-replays oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-session-demo tests/demo_test.cpp
    PRIVATE oa-kingdoms-session-demo oa-kingdoms-session-recorder
      oa-kingdoms-session-recording-test-capture oa-test-game-data oa-test-support oa-options)
  oa_kingdoms_corpus_tests(kingdoms-session-demo)
endif()
