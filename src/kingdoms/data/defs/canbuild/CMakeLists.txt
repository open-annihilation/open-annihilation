# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# What each Kingdoms builder can build, in menu order.
add_library(oa-kingdoms-data-defs-canbuild src/canbuild.cpp src/match_definitions.cpp)
add_library(oa::kingdoms::data::defs_canbuild ALIAS oa-kingdoms-data-defs-canbuild)
target_include_directories(oa-kingdoms-data-defs-canbuild PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-canbuild
  PUBLIC
    oa::formats::hpi
    oa::formats::tdf
    oa::kingdoms::data::defs_units
    oa::kingdoms::core::unit)
target_link_libraries(oa-kingdoms-data-defs-canbuild PRIVATE oa-options oa-base-text)
target_compile_features(oa-kingdoms-data-defs-canbuild PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-match-test tests/match_definitions_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-match-test
    PRIVATE oa-kingdoms-data-defs-canbuild oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-data-defs-match COMMAND oa-kingdoms-data-defs-match-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-match-data
    oa-kingdoms-data-defs-match-test --data)

  add_executable(oa-kingdoms-data-defs-canbuild-test tests/canbuild_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-canbuild-test
    PRIVATE
      oa-kingdoms-data-defs-canbuild
      oa-kingdoms-data-defs-units
      oa-formats-hpi
      oa-formats-tdf
      oa-test-support
      oa-test-game-data
      oa-options)
  add_test(NAME kingdoms-data-defs-canbuild COMMAND oa-kingdoms-data-defs-canbuild-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-canbuild-data
    oa-kingdoms-data-defs-canbuild-test --data)
endif()
