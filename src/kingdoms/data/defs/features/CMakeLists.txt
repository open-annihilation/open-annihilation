# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms feature definitions from feature files.
add_library(oa-kingdoms-data-defs-features src/features.cpp)
add_library(oa::kingdoms::data::defs_features ALIAS oa-kingdoms-data-defs-features)
target_include_directories(oa-kingdoms-data-defs-features PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-features
  PUBLIC oa::formats::tdf oa::kingdoms::core::combat oa::kingdoms::core::game)
target_link_libraries(oa-kingdoms-data-defs-features
  PRIVATE oa::formats::hpi oa::base::game_math oa-base-text oa-data-defs-shared oa-options)
target_link_libraries(oa-kingdoms-data-defs-features PRIVATE oa-data-feature-defs)
target_compile_features(oa-kingdoms-data-defs-features PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-features-files-test tests/feature_files_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-features-files-test
    PRIVATE oa-kingdoms-data-defs-features oa-formats-hpi oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-features-files
    COMMAND oa-kingdoms-data-defs-features-files-test)

  add_executable(oa-kingdoms-data-defs-features-test tests/features_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-features-test
    PRIVATE oa-kingdoms-data-defs-features oa-kingdoms-data-defs-sides oa-formats-hpi
            oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-data-defs-features COMMAND oa-kingdoms-data-defs-features-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-features-data
    oa-kingdoms-data-defs-features-test --data)
endif()
