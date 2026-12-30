# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The mutator picker's model and its screen: which mutators are on, in which
# order, with which options and clash mode, and the kit window that draws
# them. It reads no file, clock, preference or network.
oa_add_module_library(oa-ui-mutator-picker src/input.cpp src/layout.cpp src/model.cpp
  src/prompts.cpp src/text.cpp
  PUBLIC oa-ui-library oa-ui-kit oa-ui-picker-screen
  PRIVATE oa-base-game-math oa-formats-oamut oa-options)

if(BUILD_TESTING)
  # Opening a set, prerequisites and their order, locked rows, refreshing,
  # conflicts, every option type and a number's values, the rows, the
  # footer, the hint, the turn-off question, and random walks.
  oa_add_module_test(ui-mutator-picker-model tests/model_test.cpp
    PRIVATE oa-ui-mutator-picker oa-formats-oamut oa-test-support oa-options)
  set_tests_properties(ui-mutator-picker-model PROPERTIES TIMEOUT 60)

  # The four questions: one mutator and several, a download before and after
  # it stops, the texts fitting at every class, and a lookup that translates.
  oa_add_module_test(ui-mutator-picker-prompts tests/prompts_test.cpp
    PRIVATE oa-ui-mutator-picker oa-ui-kit oa-ui-picker-screen-test-checks oa-test-support)
  set_tests_properties(ui-mutator-picker-prompts PROPERTIES TIMEOUT 30)

  # The pointer, a finger, the keys, typed text, the wheel and the controller.
  oa_add_module_test(ui-mutator-picker-input tests/input_test.cpp
    PRIVATE oa-ui-mutator-picker oa-ui-kit oa-ui-picker-screen-test-checks oa-test-support
      oa-options)
  set_tests_properties(ui-mutator-picker-input PROPERTIES TIMEOUT 60)

  # The screen at Compact, Regular and Large and at three windows: parts
  # inside the window, no two controls meeting, every row's grip and switch,
  # the options, Tab's order, the names, and the texts fitting.
  oa_add_module_test(ui-mutator-picker-layout tests/layout_test.cpp
    PRIVATE oa-ui-mutator-picker oa-ui-kit oa-ui-picker-screen-test-checks oa-test-support
      oa-options)
  set_tests_properties(ui-mutator-picker-layout PROPERTIES TIMEOUT 60)

  # Each picture drawn twice in the installed game's fonts, byte for byte the
  # same and nothing outside the window; with --frames DIR it writes them.
  add_executable(oa-ui-mutator-picker-draw-test tests/draw_test.cpp)
  target_link_libraries(oa-ui-mutator-picker-draw-test PRIVATE oa-ui-mutator-picker oa-ui-kit
    oa-ui-picker-screen-test-pictures oa-data-languages oa-formats-hpi
    oa-test-game-data oa-test-support oa-options)
  oa_copy_text_fonts(oa-ui-mutator-picker-draw-test
    "$<TARGET_FILE_DIR:oa-ui-mutator-picker-draw-test>")
  oa_add_game_data_test(ui-mutator-picker-draw-data oa-ui-mutator-picker-draw-test --data
    "${PROJECT_SOURCE_DIR}/languages/interface.tdf")
  set_tests_properties(ui-mutator-picker-draw-data PROPERTIES TIMEOUT 60)
endif()
