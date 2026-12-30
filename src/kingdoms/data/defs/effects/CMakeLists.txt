# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms effect, explosion and damage-flame definitions.
oa_add_module_library(oa-kingdoms-data-defs-effects src/effects.cpp src/explosions.cpp
  PUBLIC oa::formats::gaf oa::formats::tdf oa::kingdoms::core::combat
  PRIVATE oa::base::game_math oa::formats::hpi oa-options oa::kingdoms::data::tdf)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-defs-effects-explosions tests/explosions_test.cpp
    PRIVATE oa-kingdoms-data-defs-effects oa::base::bytes oa-formats-hpi oa-test-support
      oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-effects-explosions-data
    oa-kingdoms-data-defs-effects-explosions-test --data)

  oa_add_module_test(kingdoms-data-defs-effects tests/effects_test.cpp
    PRIVATE oa-kingdoms-data-defs-effects oa-formats-hpi oa-test-support oa-test-game-data
      oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-effects-data
    oa-kingdoms-data-defs-effects-test --data)
endif()
