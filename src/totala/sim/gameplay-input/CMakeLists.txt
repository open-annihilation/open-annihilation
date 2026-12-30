# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-gameplay-input src/input.cpp src/order_cursor.cpp
  PUBLIC oa-core-types oa-data-match-rules oa-sim-model-runtime oa-sim-unit-movement oa-options
    oa-sim-weapon-execution oa-sim-feature-runtime oa-sim-simulation-state
  PRIVATE oa::sim::order_scheduler oa::base::geometry)

if(BUILD_TESTING)
  oa_add_module_test(gameplay-input tests/input_test.cpp
    PRIVATE oa-sim-gameplay-input oa-test-support)
  add_executable(oa-order-cursor-test tests/order_cursor_test.cpp)
  target_link_libraries(oa-order-cursor-test PRIVATE oa-sim-gameplay-input)
  add_test(NAME gameplay-input-order-cursor COMMAND oa-order-cursor-test)
endif()
