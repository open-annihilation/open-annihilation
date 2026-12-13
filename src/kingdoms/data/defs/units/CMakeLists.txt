# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit definitions, their weapons and damage tables.
add_library(oa-kingdoms-data-defs-units src/units.cpp)
add_library(oa::kingdoms::data::defs_units ALIAS oa-kingdoms-data-defs-units)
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
  PRIVATE oa-options oa-base-game-math oa-data-move-classes)
target_compile_features(oa-kingdoms-data-defs-units PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-units-test tests/units_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-units-test
    PRIVATE
      oa-kingdoms-data-defs-units
      oa-kingdoms-data-defs-sides
      oa-formats-hpi
      oa-test-support
      oa-test-game-data
      oa-options)
  add_test(NAME kingdoms-data-defs-units COMMAND oa-kingdoms-data-defs-units-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-units-data
    oa-kingdoms-data-defs-units-test --data)
endif()
