# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms network records: the layout the shared splitter reads, and the
# routines that are not implemented yet.
add_library(oa-kingdoms-netgame-records-port
  src/net-records-01.cpp
  src/net-records-02.cpp
  src/net-records-03.cpp
  src/net-records-04.cpp
  src/net-records-05.cpp
  src/net-records-06.cpp
  src/net-records-07.cpp
  src/net-records-08.cpp
  src/net-records-09.cpp)
add_library(oa::kingdoms::netgame::records_port ALIAS oa-kingdoms-netgame-records-port)
target_include_directories(oa-kingdoms-netgame-records-port PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-records-port PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-records-port PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-records-port-01-test tests/net-records-01_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-01-test
    PRIVATE oa-kingdoms-netgame-records-port oa::kingdoms::core::net oa::netgame oa-test-support
            oa-options)
  add_test(NAME kingdoms-netgame-records-port-map-tiles
    COMMAND oa-kingdoms-netgame-records-port-01-test)

  add_executable(oa-kingdoms-netgame-records-port-02-test tests/net-records-02_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-02-test
    PRIVATE oa-kingdoms-netgame-records-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-port-feature-rows
    COMMAND oa-kingdoms-netgame-records-port-02-test)

  add_executable(oa-kingdoms-netgame-records-port-03-test tests/net-records-03_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-03-test
    PRIVATE oa-kingdoms-netgame-records-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-port-lobby-lists
    COMMAND oa-kingdoms-netgame-records-port-03-test)

  add_executable(oa-kingdoms-netgame-records-port-04-test tests/net-records-04_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-04-test
    PRIVATE oa-kingdoms-netgame-records-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-port-setup
    COMMAND oa-kingdoms-netgame-records-port-04-test)

  add_executable(oa-kingdoms-netgame-records-port-05-test tests/net-records-05_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-05-test
    PRIVATE oa-kingdoms-netgame-records-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-port-session
    COMMAND oa-kingdoms-netgame-records-port-05-test)

  add_executable(oa-kingdoms-netgame-records-port-06-test tests/net-records-06_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-06-test
    PRIVATE oa-kingdoms-netgame-records-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-port-status
    COMMAND oa-kingdoms-netgame-records-port-06-test)

  add_executable(oa-kingdoms-netgame-records-port-07-test tests/net-records-07_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-07-test
    PRIVATE oa-kingdoms-netgame-records-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-port-directed
    COMMAND oa-kingdoms-netgame-records-port-07-test)

  add_executable(oa-kingdoms-netgame-records-port-08-test tests/net-records-08_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-08-test
    PRIVATE oa-kingdoms-netgame-records-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-port-unit-records
    COMMAND oa-kingdoms-netgame-records-port-08-test)

  add_executable(oa-kingdoms-netgame-records-port-09-test tests/net-records-09_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-records-port-09-test
    PRIVATE oa-kingdoms-netgame-records-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-records-port-directories
    COMMAND oa-kingdoms-netgame-records-port-09-test)
endif()
