# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms interface languages: the translate directory, one wording per string id.
add_library(oa-kingdoms-data-languages src/languages.cpp)
add_library(oa::kingdoms::data::languages ALIAS oa-kingdoms-data-languages)
target_include_directories(oa-kingdoms-data-languages PUBLIC include)
target_link_libraries(oa-kingdoms-data-languages
  PUBLIC oa-data-defs-shared
  PRIVATE oa-base-text oa-formats-hpi oa-formats-tdf oa-options)
target_compile_features(oa-kingdoms-data-languages PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-languages-test tests/translation_test.cpp)
  target_link_libraries(oa-kingdoms-data-languages-test PRIVATE oa-kingdoms-data-languages oa-test-support oa-options)
  add_test(NAME kingdoms-data-languages COMMAND oa-kingdoms-data-languages-test)

  add_executable(oa-kingdoms-data-languages-installed-test tests/installed_test.cpp)
  target_link_libraries(oa-kingdoms-data-languages-installed-test
    PRIVATE oa-kingdoms-data-languages oa-formats-tdf oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-languages-data oa-kingdoms-data-languages-installed-test)
endif()
