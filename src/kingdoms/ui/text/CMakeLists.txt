# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms on-screen text. The kerning table and the 1-bit raster already exist.
add_library(oa-kingdoms-ui-text
  src/text-01.cpp
  src/text-02.cpp
  src/text-03.cpp
  src/text-04.cpp
  src/modern_text.cpp)
add_library(oa::kingdoms::ui::text ALIAS oa-kingdoms-ui-text)
target_include_directories(oa-kingdoms-ui-text PUBLIC include)
target_link_libraries(oa-kingdoms-ui-text
  PUBLIC oa-kingdoms-core-ui oa::formats::fnt oa-base-layout oa-present-drawing oa-platform-text-font
  PRIVATE oa-options oa-base-text oa-base-game-math)
target_compile_features(oa-kingdoms-ui-text PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-text-test
    tests/text-01_test.cpp
    tests/text-02_test.cpp
    tests/text-03_test.cpp
    tests/text-04_test.cpp)
  target_link_libraries(oa-kingdoms-ui-text-test
    PRIVATE
      oa-kingdoms-ui-text
      oa-test-support
      oa-options
      oa::formats::fnt)
  add_test(NAME kingdoms-ui-text COMMAND oa-kingdoms-ui-text-test)

  add_executable(oa-kingdoms-ui-text-captions-test tests/captions_test.cpp)
  target_link_libraries(oa-kingdoms-ui-text-captions-test
    PRIVATE oa-kingdoms-ui-text oa-test-support oa-options)
  add_test(NAME kingdoms-ui-text-captions COMMAND oa-kingdoms-ui-text-captions-test)

  add_executable(oa-kingdoms-ui-text-modern-test tests/modern_text_test.cpp)
  target_link_libraries(oa-kingdoms-ui-text-modern-test
    PRIVATE oa-kingdoms-ui-text oa-test-support oa-options)
  add_test(NAME kingdoms-ui-text-modern
    COMMAND oa-kingdoms-ui-text-modern-test "${OA_TEXT_FONTS_DIR}")

  add_executable(oa-kingdoms-ui-text-font48-test tests/font48_kerning_test.cpp)
  target_link_libraries(oa-kingdoms-ui-text-font48-test
    PRIVATE
      oa::formats::fnt
      oa-formats-hpi
      oa-test-game-data
      oa-test-support
      oa-options)
  if(COMMAND oa_add_kingdoms_game_data_test)
    oa_add_kingdoms_game_data_test(kingdoms-ui-text-font48-data oa-kingdoms-ui-text-font48-test)
  endif()
endif()
