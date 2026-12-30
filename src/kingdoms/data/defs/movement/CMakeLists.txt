# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movement classes from the movement-class definition file.
oa_add_module_library(oa-kingdoms-data-defs-movement src/movement.cpp
  PUBLIC oa::formats::tdf oa-base-layout
  PRIVATE oa-data-move-classes oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-defs-movement tests/movement_test.cpp
    PRIVATE oa-kingdoms-data-defs-movement oa-formats-hpi oa-test-support oa-test-game-data
      oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-movement-data
    oa-kingdoms-data-defs-movement-test --data)
endif()
