# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-mission-units src/mission_units.cpp src/map_units.cpp
  PUBLIC oa-core-types oa-data-campaign
  PRIVATE oa-sim-unit-tests-shared oa-options)
if(BUILD_TESTING)
  oa_add_module_test(sim-mission-units tests/mission_units_test.cpp
    PRIVATE oa-base-text oa-sim-mission-units oa-options)
  oa_add_module_test(sim-mission-scripts tests/mission_scripts_test.cpp
    PRIVATE oa-base-text oa-sim-mission-units oa-data-mission-types oa-options)
  oa_add_module_test(sim-mission-map-units tests/map_units_test.cpp
    PRIVATE oa-sim-mission-units oa-options)
  oa_add_module_test(sim-mission-order-line tests/order_line_test.cpp
    PRIVATE oa-sim-mission-units oa-sim-match-runtime oa-data-mission-types oa-test-support
      oa-options)
endif()
