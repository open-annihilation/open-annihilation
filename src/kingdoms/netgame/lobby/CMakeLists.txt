# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms battle room before a network game starts. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-lobby src/lobby.cpp)
add_library(oa::kingdoms::netgame::lobby ALIAS oa-kingdoms-netgame-lobby)
target_include_directories(oa-kingdoms-netgame-lobby PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-lobby PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-lobby PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-lobby-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-lobby-test PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-lobby COMMAND oa-kingdoms-netgame-lobby-test)
endif()
