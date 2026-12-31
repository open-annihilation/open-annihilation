# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Repeat and Pause of each factory. The orders they change are each game's.
oa_add_module_library(oa-sim-factory-controls src/factory_controls.cpp PUBLIC oa-sim-rule-state)

if(BUILD_TESTING)
  oa_add_module_test(sim-factory-controls tests/factory_controls_test.cpp
    PRIVATE oa-sim-factory-controls oa-test-support oa-options)
endif()
