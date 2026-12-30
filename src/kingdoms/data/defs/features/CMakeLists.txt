# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms feature definitions from feature files.
oa_add_module_library(oa-kingdoms-data-defs-features src/features.cpp
  PUBLIC oa::formats::tdf oa::kingdoms::core::combat oa::kingdoms::core::game
  PRIVATE oa::formats::hpi oa::base::game_math oa-base-text oa-data-defs-shared oa-options
    oa-data-feature-defs)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-defs-features-files tests/feature_files_test.cpp
    PRIVATE oa-kingdoms-data-defs-features oa-formats-hpi oa-test-support oa-options)

  oa_add_module_test(kingdoms-data-defs-features tests/features_test.cpp
    PRIVATE oa-kingdoms-data-defs-features oa-kingdoms-data-defs-sides oa-formats-hpi
      oa-test-support oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-features-data
    oa-kingdoms-data-defs-features-test --data)
endif()
