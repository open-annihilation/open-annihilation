# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms interface languages: the translate directory, one wording per string id.
oa_add_module_library(oa-kingdoms-data-languages src/languages.cpp
  PUBLIC oa-data-defs-shared
  PRIVATE oa-base-text oa-formats-hpi oa-formats-tdf oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-languages tests/translation_test.cpp
    PRIVATE oa-kingdoms-data-languages oa-test-support oa-options)

  # Plain CMake, since tests/kingdoms names this program.
  add_executable(oa-kingdoms-data-languages-installed-test tests/installed_test.cpp)
  target_link_libraries(oa-kingdoms-data-languages-installed-test
    PRIVATE oa-kingdoms-data-languages oa-formats-tdf oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-languages-data oa-kingdoms-data-languages-installed-test)
endif()
