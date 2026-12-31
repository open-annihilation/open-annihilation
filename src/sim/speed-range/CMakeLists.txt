# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The speeds a game may be set to, and the lock on them, for both games.
oa_add_module_library(oa-sim-speed-range src/speed_range.cpp
  PUBLIC oa-data-match-rules
  PRIVATE oa-options)
if(BUILD_TESTING)
  oa_add_module_test(sim-speed-range tests/speed_range_test.cpp PRIVATE oa-sim-speed-range oa-options
    oa-test-support)
endif()
