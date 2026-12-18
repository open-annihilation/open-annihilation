# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Choose a game, before either game is playing: two cards in the neutral
# tones, each with its state, its main action and Play the Demo.
add_library(oa-ui-game-picker src/picker.cpp src/draw.cpp)
add_library(oa::ui::game_picker ALIAS oa-ui-game-picker)
target_include_directories(oa-ui-game-picker PUBLIC include)
target_compile_features(oa-ui-game-picker PUBLIC cxx_std_20)
target_link_libraries(oa-ui-game-picker PUBLIC oa-ui-kit PRIVATE oa-data-languages oa-options)

if(BUILD_TESTING)
  add_executable(oa-ui-game-picker-test tests/picker_test.cpp)
  target_link_libraries(oa-ui-game-picker-test PRIVATE oa-ui-game-picker oa-ui-kit oa-test-support
    oa-options oa-platform-text-font)
  oa_copy_text_fonts(oa-ui-game-picker-test "$<TARGET_FILE_DIR:oa-ui-game-picker-test>")
  add_test(NAME ui-game-picker COMMAND oa-ui-game-picker-test)
  set_tests_properties(ui-game-picker PROPERTIES TIMEOUT 60)
endif()
