# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms sound-class definitions.
add_library(oa-kingdoms-data-defs-sounds src/sounds.cpp)
add_library(oa::kingdoms::data::defs_sounds ALIAS oa-kingdoms-data-defs-sounds)
target_include_directories(oa-kingdoms-data-defs-sounds PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-sounds
  PUBLIC oa::formats::tdf oa::kingdoms::core::game)
target_link_libraries(oa-kingdoms-data-defs-sounds PRIVATE oa::base::text oa::formats::hpi oa-options
  oa::kingdoms::data::tdf)
target_compile_features(oa-kingdoms-data-defs-sounds PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-sounds-load-test tests/sound_load_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-sounds-load-test
    PRIVATE oa-kingdoms-data-defs-sounds oa-formats-hpi oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-sounds-load COMMAND oa-kingdoms-data-defs-sounds-load-test)

  add_executable(oa-kingdoms-data-defs-sounds-test tests/sounds_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-sounds-test
    PRIVATE oa-kingdoms-data-defs-sounds oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-data-defs-sounds COMMAND oa-kingdoms-data-defs-sounds-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-sounds-data
    oa-kingdoms-data-defs-sounds-test --data)
endif()
