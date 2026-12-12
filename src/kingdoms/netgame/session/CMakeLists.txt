# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A Kingdoms network session from join to the end screen. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-session src/session.cpp)
add_library(oa::kingdoms::netgame::session ALIAS oa-kingdoms-netgame-session)
target_include_directories(oa-kingdoms-netgame-session PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-session PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-session PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-session-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-session-test PRIVATE oa-kingdoms-netgame-session oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-session COMMAND oa-kingdoms-netgame-session-test)
endif()
