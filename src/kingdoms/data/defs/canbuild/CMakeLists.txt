# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# What each Kingdoms builder can build, in menu order.
oa_add_module_library(oa-kingdoms-data-defs-canbuild src/canbuild.cpp src/match_definitions.cpp
  PUBLIC oa::formats::hpi oa::formats::tdf oa::kingdoms::data::defs_units oa::kingdoms::core::unit
  PRIVATE oa-options oa-base-text)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-defs-match tests/match_definitions_test.cpp
    PRIVATE oa-kingdoms-data-defs-canbuild oa-test-support oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-match-data
    oa-kingdoms-data-defs-match-test --data)

  oa_add_module_test(kingdoms-data-defs-canbuild tests/canbuild_test.cpp
    PRIVATE
      oa-kingdoms-data-defs-canbuild
      oa-kingdoms-data-defs-units
      oa-formats-hpi
      oa-formats-tdf
      oa-test-support
      oa-test-game-data
      oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-canbuild-data
    oa-kingdoms-data-defs-canbuild-test --data)
endif()
