# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Records a Kingdoms network game as it is played, and turns relay logs into the same file.
add_library(oa-kingdoms-session-recorder src/recorder.cpp src/relay_import.cpp)
add_library(oa::kingdoms::session::recorder ALIAS oa-kingdoms-session-recorder)
target_include_directories(oa-kingdoms-session-recorder PUBLIC include)
target_link_libraries(oa-kingdoms-session-recorder
  PUBLIC oa-kingdoms-session-recording
  PRIVATE oa-base-bytes oa-platform-shims oa-options)
target_compile_features(oa-kingdoms-session-recorder PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_library(oa-kingdoms-session-recorder-test-relay INTERFACE)
  add_library(oa::kingdoms::session::recorder_test_relay ALIAS
    oa-kingdoms-session-recorder-test-relay)
  target_include_directories(oa-kingdoms-session-recorder-test-relay INTERFACE tests)
  target_link_libraries(oa-kingdoms-session-recorder-test-relay INTERFACE
    oa-kingdoms-session-recording oa-test-support)
  add_executable(oa-kingdoms-session-recorder-test tests/recorder_test.cpp)
  target_link_libraries(oa-kingdoms-session-recorder-test
    PRIVATE oa-kingdoms-session-recorder oa-kingdoms-session-recorder-test-relay
    oa-kingdoms-session-demo oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-session-recorder COMMAND oa-kingdoms-session-recorder-test)
  oa_kingdoms_corpus_tests(kingdoms-session-recorder)
  set_tests_properties(kingdoms-session-recorder PROPERTIES TIMEOUT 180)
endif()
