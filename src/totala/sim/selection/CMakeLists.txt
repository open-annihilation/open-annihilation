# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-selection src/selection.cpp src/shortcuts.cpp
  PUBLIC oa-core-types oa-data-defs oa-data-limits
  PRIVATE oa-base-game-math oa-base-geometry oa-sim-simulation-state oa-options
    oa-sim-selection-shared)
if(BUILD_TESTING)
  oa_add_module_test(sim-selection tests/selection_test.cpp
    PRIVATE oa-base-text oa-sim-selection oa-options)
  oa_add_module_test(sim-selection-shortcuts tests/shortcuts_test.cpp
    PRIVATE oa-sim-selection oa-options)
endif()
