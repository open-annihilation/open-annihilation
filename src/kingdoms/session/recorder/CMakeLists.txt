# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Records a Kingdoms network game as it is played, and turns relay logs into the same file.
oa_add_module_library(oa-kingdoms-session-recorder src/recorder.cpp src/relay_import.cpp
  PUBLIC oa-kingdoms-session-recording
  PRIVATE oa-base-bytes oa-base-text oa-platform-shims oa-options)

if(BUILD_TESTING)
  add_library(oa-kingdoms-session-recorder-test-relay INTERFACE)
  add_library(oa::kingdoms::session::recorder_test_relay ALIAS
    oa-kingdoms-session-recorder-test-relay)
  target_include_directories(oa-kingdoms-session-recorder-test-relay INTERFACE tests)
  target_link_libraries(oa-kingdoms-session-recorder-test-relay INTERFACE
    oa-kingdoms-session-recording oa-test-support)
  oa_add_module_test(kingdoms-session-recorder tests/recorder_test.cpp
    PRIVATE oa-kingdoms-session-recorder oa-kingdoms-session-recorder-test-relay
      oa-kingdoms-session-demo oa-data-replays oa-test-game-data oa-test-support oa-options)
  oa_kingdoms_corpus_tests(kingdoms-session-recorder)
  set_tests_properties(kingdoms-session-recorder PROPERTIES TIMEOUT 180)
endif()
