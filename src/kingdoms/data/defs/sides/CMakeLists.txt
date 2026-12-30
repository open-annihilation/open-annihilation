# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms sides from the side definition file.
oa_add_module_library(oa-kingdoms-data-defs-sides src/sides.cpp
  PUBLIC oa::formats::tdf oa::kingdoms::core::game
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-defs-sides tests/sides_test.cpp
    PRIVATE oa-kingdoms-data-defs-sides oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-sides-data
    oa-kingdoms-data-defs-sides-test --data)
endif()
