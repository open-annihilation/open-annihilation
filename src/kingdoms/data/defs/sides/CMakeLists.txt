# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms sides from the side definition file.
add_library(oa-kingdoms-data-defs-sides src/sides.cpp)
add_library(oa::kingdoms::data::defs_sides ALIAS oa-kingdoms-data-defs-sides)
target_include_directories(oa-kingdoms-data-defs-sides PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-sides PUBLIC oa::formats::tdf oa::kingdoms::core::game)
target_link_libraries(oa-kingdoms-data-defs-sides PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-sides PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-sides-test tests/sides_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-sides-test
    PRIVATE oa-kingdoms-data-defs-sides oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-data-defs-sides COMMAND oa-kingdoms-data-defs-sides-test)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-sides-data
    oa-kingdoms-data-defs-sides-test --data)
endif()
