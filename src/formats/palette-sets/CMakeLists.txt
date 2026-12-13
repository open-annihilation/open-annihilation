# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Palette tables that recolour Kingdoms pictures.
add_library(oa-formats-palette-sets src/palette_sets.cpp)
add_library(oa::formats::palette_sets ALIAS oa-formats-palette-sets)
target_include_directories(oa-formats-palette-sets PUBLIC include)
target_link_libraries(oa-formats-palette-sets PUBLIC oa-base-bytes PRIVATE oa-base-game-math oa-options)
target_compile_features(oa-formats-palette-sets PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-palette-sets-test tests/tables_test.cpp)
  target_link_libraries(oa-formats-palette-sets-test PRIVATE oa-formats-palette-sets oa-test-support oa-options)
  add_test(NAME formats-palette-sets COMMAND oa-formats-palette-sets-test)

  add_executable(oa-formats-palette-sets-kingdoms-test tests/kingdoms_data_test.cpp)
  target_link_libraries(oa-formats-palette-sets-kingdoms-test PRIVATE oa-formats-palette-sets
    oa-formats-hpi oa-base-sha256 oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-palette-sets-data oa-formats-palette-sets-kingdoms-test)
  set_tests_properties(kingdoms-palette-sets-data PROPERTIES TIMEOUT 300)
endif()
