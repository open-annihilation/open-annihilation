# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Unit definitions: [UNITINFO] FBI records read from TDF text into typed
# fields.
oa_add_module_library(oa-data-unit-definitions src/unit_definitions.cpp
  PUBLIC oa-formats-tdf oa-data-defs oa-options)
if(BUILD_TESTING)
  oa_add_module_test(unit-definitions tests/unit_definitions_test.cpp
    PRIVATE oa-base-text oa-data-unit-definitions oa-test-support)
  # The installed game's unit definitions and movement classes.
  add_executable(oa-installed-units-test tests/installed_units_test.cpp)
  target_link_libraries(oa-installed-units-test PRIVATE oa-data-unit-definitions oa-data-defs-assets oa-formats-hpi oa-test-game-data)
  oa_add_game_data_test(unit-definitions-data oa-installed-units-test)
endif()
