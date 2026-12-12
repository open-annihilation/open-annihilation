# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A Kingdoms network match once play has started. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-match src/match.cpp)
add_library(oa::kingdoms::netgame::match ALIAS oa-kingdoms-netgame-match)
target_include_directories(oa-kingdoms-netgame-match PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-match PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-match PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-match-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-match-test PRIVATE oa-kingdoms-netgame-match oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-match COMMAND oa-kingdoms-netgame-match-test)
endif()
