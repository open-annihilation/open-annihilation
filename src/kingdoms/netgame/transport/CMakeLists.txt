# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms network transport.
add_library(oa-kingdoms-netgame-transport
  src/net-transport-01.cpp
  src/net-transport-02.cpp
  src/net-transport-03.cpp
  src/net-transport-04.cpp
  src/net-transport-05.cpp
  src/net-transport-06.cpp)
add_library(oa::kingdoms::netgame::transport ALIAS oa-kingdoms-netgame-transport)
target_include_directories(oa-kingdoms-netgame-transport PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-transport
  PUBLIC oa-kingdoms-core-game oa-netgame-transport oa-kingdoms-core-net
  PRIVATE oa-base-rand15 oa-kingdoms-netgame-records oa-options)
target_compile_features(oa-kingdoms-netgame-transport PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-transport-test tests/transport_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-transport-test
    PRIVATE oa-kingdoms-netgame-transport oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-transport COMMAND oa-kingdoms-netgame-transport-test)

  add_executable(oa-kingdoms-netgame-transport-01-test tests/net-transport-01_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-transport-01-test
    PRIVATE oa-kingdoms-netgame-transport oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-transport-01 COMMAND oa-kingdoms-netgame-transport-01-test)

  add_executable(oa-kingdoms-netgame-transport-02-test tests/net-transport-02_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-transport-02-test
    PRIVATE oa-kingdoms-netgame-transport oa-base-rand15 oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-transport-02 COMMAND oa-kingdoms-netgame-transport-02-test)

  add_executable(oa-kingdoms-netgame-transport-03-test tests/net-transport-03_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-transport-03-test
    PRIVATE oa-kingdoms-netgame-transport oa-kingdoms-core-net oa-base-rand15 oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-transport-03 COMMAND oa-kingdoms-netgame-transport-03-test)

  add_executable(oa-kingdoms-netgame-transport-04-test tests/net-transport-04_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-transport-04-test
    PRIVATE oa-kingdoms-netgame-transport oa-kingdoms-core-net oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-transport-04 COMMAND oa-kingdoms-netgame-transport-04-test)

  add_executable(oa-kingdoms-netgame-transport-05-test tests/net-transport-05_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-transport-05-test
    PRIVATE oa-kingdoms-netgame-transport oa-formats-sqsh oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-transport-05 COMMAND oa-kingdoms-netgame-transport-05-test)

  add_executable(oa-kingdoms-netgame-transport-06-test tests/net-transport-06_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-transport-06-test
    PRIVATE oa-kingdoms-netgame-transport oa-ui-traffic-readout oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-transport-06 COMMAND oa-kingdoms-netgame-transport-06-test)

  add_executable(oa-kingdoms-netgame-transport-corpus-test tests/transport_corpus_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-transport-corpus-test
    PRIVATE oa-kingdoms-netgame-transport oa-kingdoms-session-recording oa-netgame
      oa-base-zstd oa-base-sha256 oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-transport-corpus
    COMMAND oa-kingdoms-netgame-transport-corpus-test)
  oa_kingdoms_corpus_tests(kingdoms-netgame-transport-corpus)
  set_tests_properties(kingdoms-netgame-transport-corpus PROPERTIES TIMEOUT 120)
endif()
