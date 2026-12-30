# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Stall timeout, seat drop, host handover, integrity notices and map transfer
# bindings for a Kingdoms network game.
oa_add_module_library(oa-kingdoms-netgame-control src/control.cpp
  PUBLIC oa-kingdoms-core-game oa-kingdoms-core-ui oa-kingdoms-netgame-records
    oa-kingdoms-ui-frontend
  PRIVATE oa-base-text oa-formats-hpi oa-platform-shims oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-netgame-control tests/control_test.cpp
    PRIVATE oa-kingdoms-netgame-control oa-kingdoms-netgame-records oa-kingdoms-netgame-lobby
      oa-kingdoms-netgame-match-status oa-kingdoms-sim-core oa-formats-hpi oa-test-support
      oa-options)
endif()
