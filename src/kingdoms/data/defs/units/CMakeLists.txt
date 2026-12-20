# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit definitions, their weapons and damage tables.
add_library(oa-kingdoms-data-defs-units src/units.cpp src/unit_filter.cpp src/mission_units.cpp)
add_library(oa::kingdoms::data::defs_units ALIAS oa-kingdoms-data-defs-units)
target_sources(oa-kingdoms-data-defs-units PRIVATE src/snapshot.cpp)
target_sources(oa-kingdoms-data-defs-units PRIVATE src/expression.cpp)
target_sources(oa-kingdoms-data-defs-units PRIVATE src/table_digest.cpp)
target_include_directories(oa-kingdoms-data-defs-units PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-units
  PUBLIC
    oa::formats::tdf
    oa::formats::hpi
    oa::kingdoms::core::unit
    oa::kingdoms::core::combat
    oa::kingdoms::core::game
    oa::kingdoms::data::defs_movement)
target_link_libraries(oa-kingdoms-data-defs-units
  PRIVATE oa-options oa::kingdoms::data::tdf oa::base::text oa-base-game-math oa-data-defs-shared
    oa-data-move-classes oa-base-sha256)
target_compile_features(oa-kingdoms-data-defs-units PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-units-mission-test tests/mission_units_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-units-mission-test
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-units-mission COMMAND oa-kingdoms-data-defs-units-mission-test)

  add_executable(oa-kingdoms-data-defs-units-filter-test tests/unit_filter_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-units-filter-test
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-data-defs-units-filter COMMAND oa-kingdoms-data-defs-units-filter-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-units-filter-data
    oa-kingdoms-data-defs-units-filter-test --data)

  add_executable(oa-kingdoms-data-defs-units-expression-test tests/expression_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-units-expression-test
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-units-expression COMMAND oa-kingdoms-data-defs-units-expression-test)
  add_executable(oa-kingdoms-data-defs-units-test tests/units_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-units-test
    PRIVATE
      oa-kingdoms-data-defs-units
      oa-kingdoms-data-defs-sides
      oa-formats-hpi
      oa-test-support
      oa-test-game-data
      oa-options)
  add_executable(oa-kingdoms-data-defs-units-snapshot-test tests/snapshot_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-units-snapshot-test
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-units-snapshot COMMAND oa-kingdoms-data-defs-units-snapshot-test)
  add_test(NAME kingdoms-data-defs-units COMMAND oa-kingdoms-data-defs-units-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-units-data
    oa-kingdoms-data-defs-units-test --data)
endif()

target_sources(oa-kingdoms-data-defs-units PRIVATE src/categories.cpp)
if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-units-categories-test tests/categories_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-units-categories-test
    PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-units-categories COMMAND oa-kingdoms-data-defs-units-categories-test)
endif()
