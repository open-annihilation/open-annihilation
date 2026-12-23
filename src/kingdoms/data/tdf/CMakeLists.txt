# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms definition text. The shared reader parses it.
add_library(oa-kingdoms-data-tdf src/tdf-01.cpp src/tdf-02.cpp src/tdf-03.cpp src/tdf-04.cpp src/tdf-05.cpp src/asset_open.cpp)
add_library(oa::kingdoms::data::tdf ALIAS oa-kingdoms-data-tdf)
target_include_directories(oa-kingdoms-data-tdf PUBLIC include)
target_link_libraries(oa-kingdoms-data-tdf PRIVATE oa-options oa-base-text oa-base-bytes)
target_link_libraries(oa-kingdoms-data-tdf PUBLIC oa-base-layout oa::formats::tdf oa::formats::hpi)
target_compile_features(oa-kingdoms-data-tdf PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-tdf-test tests/tdf-01_test.cpp)
  target_link_libraries(oa-kingdoms-data-tdf-test
    PRIVATE oa-kingdoms-data-tdf oa-test-support oa-options)
  add_test(NAME kingdoms-data-tdf COMMAND oa-kingdoms-data-tdf-test)

  add_executable(oa-kingdoms-data-tdf-loads-test tests/tdf-02_test.cpp)
  target_link_libraries(oa-kingdoms-data-tdf-loads-test
    PRIVATE oa-kingdoms-data-tdf oa-test-support oa-options)
  add_test(NAME kingdoms-data-tdf-loads COMMAND oa-kingdoms-data-tdf-loads-test)

  add_executable(oa-kingdoms-data-tdf-sections-test tests/tdf-03_test.cpp)
  target_link_libraries(oa-kingdoms-data-tdf-sections-test
    PRIVATE oa-kingdoms-data-tdf oa-test-support oa-options oa::formats::tdf)
  add_test(NAME kingdoms-data-tdf-sections COMMAND oa-kingdoms-data-tdf-sections-test)

  add_executable(oa-kingdoms-data-tdf-lists-test tests/tdf-05_test.cpp)
  target_link_libraries(oa-kingdoms-data-tdf-lists-test
    PRIVATE oa-kingdoms-data-tdf oa-test-support oa-options)
  add_test(NAME kingdoms-data-tdf-lists COMMAND oa-kingdoms-data-tdf-lists-test)

  add_executable(oa-kingdoms-data-tdf-reader-test tests/tdf-04_test.cpp)
  target_link_libraries(oa-kingdoms-data-tdf-reader-test
    PRIVATE oa-kingdoms-data-tdf oa-test-support oa-options oa::formats::tdf oa::formats::hpi)
  add_test(NAME kingdoms-data-tdf-reader COMMAND oa-kingdoms-data-tdf-reader-test)

  add_executable(oa-kingdoms-data-tdf-installed-test tests/installed_test.cpp)
  target_link_libraries(oa-kingdoms-data-tdf-installed-test
    PRIVATE oa-kingdoms-data-tdf oa-formats-tdf oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-data-tdf-installed-data COMMAND oa-kingdoms-data-tdf-installed-test)
  oa_kingdoms_game_data_tests(kingdoms-data-tdf-installed-data)
endif()
