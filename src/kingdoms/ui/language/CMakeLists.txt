# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The language a Kingdoms game shows, and the speech folder that goes with it.
oa_add_module_library(oa-kingdoms-ui-language src/language.cpp
  PUBLIC oa-kingdoms-data-languages
  PRIVATE oa-base-text oa-data-languages oa-formats-hpi oa-platform-locale oa-platform-shims
    oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-language tests/language_test.cpp
    PRIVATE oa-kingdoms-ui-language oa-data-languages oa-test-support oa-options)

  oa_add_module_test(kingdoms-ui-language-screens-data tests/screens_test.cpp
    PRIVATE oa-kingdoms-ui-language oa-kingdoms-data-languages oa-formats-gui oa-formats-hpi
      oa-formats-tdf oa-test-game-data oa-test-support oa-options)
  oa_kingdoms_game_data_tests(kingdoms-ui-language-screens-data)
endif()
