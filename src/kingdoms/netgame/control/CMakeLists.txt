# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Pause, speed and leaving a Kingdoms network game. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-control src/control.cpp)
add_library(oa::kingdoms::netgame::control ALIAS oa-kingdoms-netgame-control)
target_include_directories(oa-kingdoms-netgame-control PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-control PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-control PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-control-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-control-test PRIVATE oa-kingdoms-netgame-control oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-control COMMAND oa-kingdoms-netgame-control-test)
endif()
