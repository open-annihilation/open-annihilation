# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Palette selection and interface pictures.
oa_add_module_library(oa-kingdoms-present-palette src/palette.cpp
  PUBLIC oa-kingdoms-present-surface oa-formats-palette-sets
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-palette tests/blend.cpp
    PRIVATE oa-kingdoms-present-palette oa-kingdoms-present-core oa-test-support oa-options)

  oa_add_module_test(kingdoms-present-palette-data tests/install.cpp
    PRIVATE oa-kingdoms-present-palette oa-kingdoms-present-core oa-formats-hpi oa-base-sha256
      oa-test-game-data oa-test-support oa-options)
  oa_kingdoms_game_data_tests(kingdoms-present-palette-data)
  set_tests_properties(kingdoms-present-palette-data PROPERTIES TIMEOUT 300)
endif()
