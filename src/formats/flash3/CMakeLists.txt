# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Flash 3 still frames and the converted Atlas of Darien.
add_library(oa-formats-flash3 src/draw.cpp src/atlas.cpp)
add_library(oa::formats::flash3 ALIAS oa-formats-flash3)
target_include_directories(oa-formats-flash3 PUBLIC include)
target_link_libraries(oa-formats-flash3 PUBLIC oa-formats-jpeg oa-formats-png PRIVATE oa-options)
target_compile_features(oa-formats-flash3 PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-flash3-test tests/still_test.cpp)
  target_link_libraries(oa-formats-flash3-test PRIVATE oa-formats-flash3 oa-test-support oa-options)
  add_test(NAME formats-flash3 COMMAND oa-formats-flash3-test)
  set_tests_properties(formats-flash3 PROPERTIES TIMEOUT 60)

  if(COMMAND oa_kingdoms_game_data_tests)
    add_executable(oa-kingdoms-atlas-test tests/atlas_test.cpp)
    target_link_libraries(oa-kingdoms-atlas-test PRIVATE oa-formats-flash3 oa-test-game-data
      oa-test-support oa-options)
    add_test(NAME kingdoms-atlas-pages-data COMMAND oa-kingdoms-atlas-test)
    oa_kingdoms_game_data_tests(kingdoms-atlas-pages-data)
    set_tests_properties(kingdoms-atlas-pages-data PROPERTIES TIMEOUT 180)
  endif()
endif()
