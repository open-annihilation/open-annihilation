# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit definitions, their weapons and damage tables.
oa_add_module_library(oa-kingdoms-data-defs-units src/units.cpp src/unit_filter.cpp
  src/mission_units.cpp src/snapshot.cpp src/expression.cpp src/table_digest.cpp src/categories.cpp
  PUBLIC
    oa::formats::tdf
    oa::formats::hpi
    oa::kingdoms::core::unit
    oa::kingdoms::core::combat
    oa::kingdoms::core::game
    oa::kingdoms::data::defs_movement
  PRIVATE
    oa-options
    oa::kingdoms::data::tdf
    oa::base::text
    oa-base-game-math
    oa-data-defs-shared
    oa-data-move-classes
    oa-base-sha256)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-defs-units-mission tests/mission_units_test.cpp
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-options)

  oa_add_module_test(kingdoms-data-defs-units-filter tests/unit_filter_test.cpp
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-units-filter-data
    oa-kingdoms-data-defs-units-filter-test --data)

  oa_add_module_test(kingdoms-data-defs-units-expression tests/expression_test.cpp
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-options)
  oa_add_module_test(kingdoms-data-defs-units tests/units_test.cpp
    PRIVATE
      oa-kingdoms-data-defs-units
      oa-kingdoms-data-defs-sides
      oa-formats-hpi
      oa-test-support
      oa-test-game-data
      oa-options)
  oa_add_module_test(kingdoms-data-defs-units-snapshot tests/snapshot_test.cpp
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-units-data
    oa-kingdoms-data-defs-units-test --data)

  oa_add_module_test(kingdoms-data-defs-units-categories tests/categories_test.cpp
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-options)
endif()
