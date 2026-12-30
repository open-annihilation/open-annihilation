# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-detection src/detection.cpp
  PUBLIC oa-core-types
  PRIVATE oa-base-game-math oa-options)
if(BUILD_TESTING)
  oa_add_module_test(sim-detection tests/detection_test.cpp PRIVATE oa-sim-detection oa-options)
endif()
