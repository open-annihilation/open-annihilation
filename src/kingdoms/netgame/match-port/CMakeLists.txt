# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# What a Kingdoms network match does while it is being played.
add_library(oa-kingdoms-netgame-match-port src/net-match-01.cpp)
add_library(oa::kingdoms::netgame::match_port ALIAS oa-kingdoms-netgame-match-port)
target_include_directories(oa-kingdoms-netgame-match-port PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-match-port
  PUBLIC oa::kingdoms::core::game
  PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-match-port PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-match-port-status-test tests/net-match-01_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-match-port-status-test
    PRIVATE oa-kingdoms-netgame-match-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-match-port COMMAND oa-kingdoms-netgame-match-port-status-test)
endif()
