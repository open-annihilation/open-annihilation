# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movement classes from the movement-class definition file.
add_library(oa-kingdoms-data-defs-movement src/movement.cpp)
add_library(oa::kingdoms::data::defs_movement ALIAS oa-kingdoms-data-defs-movement)
target_include_directories(oa-kingdoms-data-defs-movement PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-movement PUBLIC oa::formats::tdf oa-base-layout)
target_link_libraries(oa-kingdoms-data-defs-movement PRIVATE oa-data-move-classes)
target_link_libraries(oa-kingdoms-data-defs-movement PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-movement PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-movement-test tests/movement_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-movement-test
    PRIVATE oa-kingdoms-data-defs-movement oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-data-defs-movement COMMAND oa-kingdoms-data-defs-movement-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-movement-data
    oa-kingdoms-data-defs-movement-test --data)
endif()
