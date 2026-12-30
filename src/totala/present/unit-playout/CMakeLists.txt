# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The smooth playout of the units of players this machine does not simulate.
oa_add_module_library(oa-present-unit-playout src/unit_playout.cpp
  PUBLIC oa-core-types
  PRIVATE oa-options)

if(BUILD_TESTING)
  # Synthetic arrivals of an owner's records; the followed players are
  # checked against the simulation's locally simulated owners.
  oa_add_module_test(present-unit-playout tests/unit_playout_test.cpp
    PRIVATE oa-present-unit-playout oa-sim-simulation-state oa-options)
endif()
