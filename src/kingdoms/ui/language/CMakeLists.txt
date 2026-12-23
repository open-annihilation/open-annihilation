# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The language a Kingdoms game shows, and the speech folder that goes with it.
add_library(oa-kingdoms-ui-language src/language.cpp)
add_library(oa::kingdoms::ui::language ALIAS oa-kingdoms-ui-language)
target_include_directories(oa-kingdoms-ui-language PUBLIC include)
target_link_libraries(oa-kingdoms-ui-language
  PUBLIC oa-kingdoms-data-languages
  PRIVATE oa-base-text oa-data-languages oa-formats-hpi oa-platform-locale oa-platform-shims oa-options)
target_compile_features(oa-kingdoms-ui-language PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-language-test tests/language_test.cpp)
  target_link_libraries(oa-kingdoms-ui-language-test PRIVATE oa-kingdoms-ui-language oa-data-languages oa-test-support oa-options)
  add_test(NAME kingdoms-ui-language COMMAND oa-kingdoms-ui-language-test)

  add_executable(oa-kingdoms-ui-language-screens-test tests/screens_test.cpp)
  target_link_libraries(oa-kingdoms-ui-language-screens-test
    PRIVATE oa-kingdoms-ui-language oa-kingdoms-data-languages oa-formats-gui oa-formats-hpi
      oa-formats-tdf oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-ui-language-screens-data oa-kingdoms-ui-language-screens-test)
endif()
