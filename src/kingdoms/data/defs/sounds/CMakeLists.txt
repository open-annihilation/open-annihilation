# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms sound-class definitions.
oa_add_module_library(oa-kingdoms-data-defs-sounds src/sounds.cpp
  PUBLIC oa::formats::tdf oa::kingdoms::core::game
  PRIVATE oa::base::text oa::formats::hpi oa-options oa::kingdoms::data::tdf)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-defs-sounds-load tests/sound_load_test.cpp
    PRIVATE oa-kingdoms-data-defs-sounds oa-formats-hpi oa-test-support oa-options)

  oa_add_module_test(kingdoms-data-defs-sounds tests/sounds_test.cpp
    PRIVATE oa-kingdoms-data-defs-sounds oa-formats-hpi oa-test-support oa-test-game-data
      oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-sounds-data
    oa-kingdoms-data-defs-sounds-test --data)
endif()
