# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Opening a Kingdoms network game from the battle room. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-launch src/launch.cpp)
add_library(oa::kingdoms::netgame::launch ALIAS oa-kingdoms-netgame-launch)
target_include_directories(oa-kingdoms-netgame-launch PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-launch PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-launch PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-launch-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-launch-test PRIVATE oa-kingdoms-netgame-launch oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-launch COMMAND oa-kingdoms-netgame-launch-test)
endif()
