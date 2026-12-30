# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Choose a game, before either game is playing: two cards in the neutral
# tones, each with its state, its main action and Play the Demo.
oa_add_module_library(oa-ui-game-picker src/picker.cpp src/draw.cpp
  PUBLIC oa-ui-kit
  PRIVATE oa-data-languages oa-options)

if(BUILD_TESTING)
  oa_add_module_test(ui-game-picker tests/picker_test.cpp
    PRIVATE oa-ui-game-picker oa-ui-kit oa-test-support oa-options oa-platform-text-font)
  oa_copy_text_fonts(oa-ui-game-picker-test "$<TARGET_FILE_DIR:oa-ui-game-picker-test>")
  set_tests_properties(ui-game-picker PROPERTIES TIMEOUT 60)
endif()
