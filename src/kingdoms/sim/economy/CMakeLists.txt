# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms economy. Each seat's mogrium pool.
oa_add_module_library(oa-kingdoms-sim-economy src/pool.cpp
  PUBLIC oa::kingdoms::core::game oa::kingdoms::sim::ai oa::kingdoms::sim::orders
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-economy tests/pool_test.cpp
    PRIVATE oa-kingdoms-sim-economy oa-test-support oa-options)
endif()
