# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# In-game command console, cheats, debug hotkeys and the mission tag table.
oa_add_module_library(oa-ui-console src/commands.cpp src/debug_hotkeys.cpp src/unit_tags.cpp
  PUBLIC oa-core-types oa-data-campaign oa-data-match-rules oa-ui-services
  PRIVATE oa-present-drawing oa-ui-label-table oa-sim-simulation-state oa-options oa-sim-ai
    oa-data-mission-types)

if(BUILD_TESTING)
  oa_add_module_test(ui-console tests/console_test.cpp
    PRIVATE oa-ui-console oa-sim-scenario oa-options)
  oa_add_module_test(ui-console-unit-tags tests/unit_tags_test.cpp
    PRIVATE oa-ui-console oa-data-mission-types oa-options)
endif()
