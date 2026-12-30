# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-speed src/speed.cpp
  PUBLIC oa-sim-messages oa-core-types oa-data-match-rules
  PRIVATE oa-options)
if(BUILD_TESTING)
  oa_add_module_test(sim-speed tests/speed_test.cpp PRIVATE oa-sim-speed oa-options)
endif()
