# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Watching a recorded Kingdoms game: its seats, and its records tick by tick.
add_library(oa-kingdoms-session-demo src/demo.cpp)
add_library(oa::kingdoms::session::demo ALIAS oa-kingdoms-session-demo)
target_include_directories(oa-kingdoms-session-demo PUBLIC include)
target_link_libraries(oa-kingdoms-session-demo
  PUBLIC oa-kingdoms-netgame-lobby oa-kingdoms-session-recording
  PRIVATE oa-kingdoms-netgame-records oa-base-text oa-options)
target_compile_features(oa-kingdoms-session-demo PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-session-demo-test tests/demo_test.cpp)
  target_link_libraries(oa-kingdoms-session-demo-test
    PRIVATE oa-kingdoms-session-demo oa-kingdoms-session-recorder oa-kingdoms-session-recording
      oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-session-demo COMMAND oa-kingdoms-session-demo-test)
  oa_kingdoms_corpus_tests(kingdoms-session-demo)
endif()
