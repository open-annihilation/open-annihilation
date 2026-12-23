# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms effect, explosion and damage-flame definitions.
add_library(oa-kingdoms-data-defs-effects src/effects.cpp src/explosions.cpp)
add_library(oa::kingdoms::data::defs_effects ALIAS oa-kingdoms-data-defs-effects)
target_include_directories(oa-kingdoms-data-defs-effects PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-effects
  PUBLIC oa::formats::gaf oa::formats::tdf oa::kingdoms::core::combat)
target_link_libraries(oa-kingdoms-data-defs-effects PRIVATE oa::base::game_math oa::formats::hpi oa-options
  oa::kingdoms::data::tdf)
target_compile_features(oa-kingdoms-data-defs-effects PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-effects-explosions-test tests/explosions_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-effects-explosions-test
    PRIVATE oa-kingdoms-data-defs-effects oa::base::bytes oa-formats-hpi
      oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-data-defs-effects-explosions COMMAND oa-kingdoms-data-defs-effects-explosions-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-effects-explosions-data
    oa-kingdoms-data-defs-effects-explosions-test --data)

  add_executable(oa-kingdoms-data-defs-effects-test tests/effects_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-effects-test
    PRIVATE oa-kingdoms-data-defs-effects oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-data-defs-effects COMMAND oa-kingdoms-data-defs-effects-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-effects-data
    oa-kingdoms-data-defs-effects-test --data)
endif()
