# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms on-screen text. The kerning table and the 1-bit raster already exist.
oa_add_module_library(oa-kingdoms-ui-text src/text.cpp src/startup.cpp src/fonts.cpp
  src/modern_text.cpp
  PUBLIC oa-kingdoms-core-ui oa::formats::fnt oa-base-layout oa-present-drawing
    oa-platform-text-font
  PRIVATE oa-options oa-base-text oa-base-game-math oa-present-game-text)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-text tests/text_test.cpp tests/startup_test.cpp
    tests/fonts_test.cpp
    PRIVATE oa-kingdoms-ui-text oa-test-support oa-options oa::formats::fnt)
  oa_add_module_test(kingdoms-ui-text-captions tests/captions_test.cpp
    PRIVATE oa-kingdoms-ui-text oa-test-support oa-options)

  add_executable(oa-kingdoms-ui-text-modern-test tests/modern_text_test.cpp)
  target_link_libraries(oa-kingdoms-ui-text-modern-test
    PRIVATE oa-kingdoms-ui-text oa-present-game-text oa-test-support oa-options)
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
