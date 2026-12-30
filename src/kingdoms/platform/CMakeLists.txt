# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms services the game asks of the machine it runs on: its options,
# the performance counter, and the log lines that stand in for its error
# log, assert and memory windows, and its debug helper.
oa_add_module_library(oa-kingdoms-platform src/clock.cpp src/options.cpp src/reports.cpp
  PUBLIC oa-platform-shims oa-kingdoms-core-game
  PRIVATE oa-options oa-base-text)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-platform tests/platform_test.cpp
    PRIVATE oa-kingdoms-platform oa-test-support oa-options)
endif()
