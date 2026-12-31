# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Where a unit that stands on a building site goes. The units and their orders are each game's.
oa_add_module_library(oa-sim-site-clearing src/site_clearing.cpp PUBLIC oa-base-game-math)

if(BUILD_TESTING)
  oa_add_module_test(sim-site-clearing tests/site_clearing_test.cpp
    PRIVATE oa-sim-site-clearing oa-test-support oa-options)
endif()
