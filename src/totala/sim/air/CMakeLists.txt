# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-air src/goal.cpp src/driver.cpp src/flight.cpp
  PUBLIC oa-sim-air-flight-shared oa-sim-air-goal-shared oa-core-types oa-base-game-math
    oa-sim-unit-movement oa-sim-ground-orders oa-options)

if(BUILD_TESTING)
  oa_add_module_test(air-descent tests/descent_test.cpp PRIVATE oa-sim-air oa-test-support)
  oa_add_module_test(air-air tests/air_test.cpp PRIVATE oa-sim-air)
  oa_add_module_test(air-goal tests/goal_test.cpp PRIVATE oa-sim-air oa-test-support)
endif()
