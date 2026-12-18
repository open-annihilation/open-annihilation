# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The identity a Kingdoms network session publishes on the shared transport.
add_library(oa-kingdoms-netgame-session src/session.cpp)
add_library(oa::kingdoms::netgame::session ALIAS oa-kingdoms-netgame-session)
target_include_directories(oa-kingdoms-netgame-session PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-session
  PUBLIC
    oa-netgame-transport
    oa-kingdoms-core-game
    oa-kingdoms-core-net
    oa-kingdoms-netgame-transport
  PRIVATE
    oa-options)
target_compile_features(oa-kingdoms-netgame-session PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-session-test tests/session_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-session-test
    PRIVATE
      oa-kingdoms-netgame-session
      oa-test-game-data
      oa-test-support
      oa-options)
  # Registered in this file, then marked as a corpus test. The corpus mark
  # alone does not name the program the test runs.
  add_test(NAME kingdoms-netgame-session-data COMMAND oa-kingdoms-netgame-session-test)
  oa_kingdoms_corpus_tests(kingdoms-netgame-session-data)
endif()
