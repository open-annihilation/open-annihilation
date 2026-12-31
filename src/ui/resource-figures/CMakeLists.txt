# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The figures of a player's row in the resource panel (ui.resource-panel). The
# amounts are the caller's.
oa_add_module_library(oa-ui-resource-figures src/resource_figures.cpp)

if(BUILD_TESTING)
  oa_add_module_test(ui-resource-figures tests/resource_figures_test.cpp
    PRIVATE oa-ui-resource-figures oa-test-support)
endif()
