# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms network match bound to the records of this game. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-match-port src/match_port.cpp)
add_library(oa::kingdoms::netgame::match_port ALIAS oa-kingdoms-netgame-match-port)
target_include_directories(oa-kingdoms-netgame-match-port PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-match-port PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-match-port PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-match-port-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-match-port-test PRIVATE oa-kingdoms-netgame-match-port oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-match-port COMMAND oa-kingdoms-netgame-match-port-test)
endif()
