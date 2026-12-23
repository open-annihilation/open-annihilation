# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Shared interface translation table and YardMap/footprint helpers used by both games.
add_library(oa-data-defs-shared
  src/flag_keys.cpp
  src/translation_table.cpp
  src/yard_map.cpp)
add_library(oa::data::defs_shared ALIAS oa-data-defs-shared)
target_include_directories(oa-data-defs-shared PUBLIC include)
target_compile_features(oa-data-defs-shared PUBLIC cxx_std_20)
target_link_libraries(oa-data-defs-shared PUBLIC oa-base-game-math)
target_link_libraries(oa-data-defs-shared
  PUBLIC oa-formats-tdf
  PRIVATE oa-base-text)
if(TARGET oa-options)
  target_link_libraries(oa-data-defs-shared PUBLIC oa-options)
endif()

if(BUILD_TESTING)
  add_executable(oa-data-defs-shared-test tests/defs_shared_test.cpp)
  target_link_libraries(oa-data-defs-shared-test
    PRIVATE oa-data-defs-shared oa-test-support)
  add_test(NAME data-defs-shared COMMAND oa-data-defs-shared-test)
endif()
