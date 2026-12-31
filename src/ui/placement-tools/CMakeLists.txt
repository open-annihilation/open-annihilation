# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Where snapped clicks, drawn rows of buildings and drawn moves go. Clicks, orders and
# drawing are the caller's.
oa_add_module_library(oa-ui-placement-tools src/placement_tools.cpp src/move_formation.cpp)

if(BUILD_TESTING)
  oa_add_module_test(ui-placement-tools tests/placement_tools_test.cpp
    PRIVATE oa-ui-placement-tools oa-test-support oa-options)
endif()
