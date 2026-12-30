# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-trace src/trace.cpp
  PUBLIC oa-base-fnv1a oa-core-types oa-sim-trace-stream
  PRIVATE oa-options)
if(BUILD_TESTING)
  oa_add_module_test(sim-trace tests/trace_test.cpp PRIVATE oa-sim-trace oa-options)
endif()
