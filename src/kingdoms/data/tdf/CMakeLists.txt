# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms definition text. The shared reader parses it.
oa_add_module_library(oa-kingdoms-data-tdf src/tdf.cpp src/reader.cpp src/asset_open.cpp
  PUBLIC oa-base-layout oa::formats::tdf oa::formats::hpi
  PRIVATE oa-options oa-base-text oa-base-bytes)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-tdf tests/tdf_test.cpp
    PRIVATE oa-kingdoms-data-tdf oa-test-support oa-options)
  oa_add_module_test(kingdoms-data-tdf-sections tests/child_count_test.cpp
    PRIVATE oa-kingdoms-data-tdf oa-test-support oa-options oa::formats::tdf)
  oa_add_module_test(kingdoms-data-tdf-reader tests/reader_test.cpp
    PRIVATE oa-kingdoms-data-tdf oa-test-support oa-options oa::formats::tdf oa::formats::hpi)

  oa_add_module_test(kingdoms-data-tdf-installed-data tests/installed_test.cpp
    PRIVATE oa-kingdoms-data-tdf oa-formats-tdf oa-formats-hpi oa-test-game-data oa-test-support
      oa-options)
  oa_kingdoms_game_data_tests(kingdoms-data-tdf-installed-data)
endif()
