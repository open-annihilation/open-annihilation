# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Stall timeout, seat drop, host handover, integrity notices and map transfer
# bindings for a Kingdoms network game.
add_library(oa-kingdoms-netgame-control src/control.cpp)
add_library(oa::kingdoms::netgame::control ALIAS oa-kingdoms-netgame-control)
target_include_directories(oa-kingdoms-netgame-control PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-control
  PUBLIC oa-kingdoms-core-game oa-kingdoms-core-ui oa-kingdoms-netgame-records oa-kingdoms-ui-frontend
  PRIVATE oa-base-text oa-formats-hpi oa-platform-shims oa-options)
target_compile_features(oa-kingdoms-netgame-control PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-control-test tests/control_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-control-test
    PRIVATE oa-kingdoms-netgame-control oa-kingdoms-netgame-records oa-kingdoms-netgame-lobby
      oa-kingdoms-netgame-match-status oa-kingdoms-sim-core oa-formats-hpi oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-control COMMAND oa-kingdoms-netgame-control-test)
endif()
