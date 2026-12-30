# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The brain seat picker's model and its screen: which brain a computer seat
# plays, at which level, with which options, the kit window that draws the
# list, the details and the footer, and the load question a saved game asks.
# It reads no file, clock, preference or network.
oa_add_module_library(oa-ui-brain-picker src/input.cpp src/layout.cpp src/model.cpp src/text.cpp
  src/prompts.cpp src/menu.cpp
  PUBLIC oa-ui-library oa-ui-kit oa-ui-picker-screen oa-data-brain-library
  PRIVATE oa-ui-mutator-picker oa-options)

if(BUILD_TESTING)
  # Opening on a seat's choice, levels and options kept or mended, a brain
  # that cannot play, every change, the rows, the details, the summary, the
  # seat's label and hover card, and a lookup that translates.
  oa_add_module_test(ui-brain-picker-model tests/model_test.cpp
    PRIVATE oa-ui-brain-picker oa-test-support oa-options)
  set_tests_properties(ui-brain-picker-model PROPERTIES TIMEOUT 60)

  # The pointer, a finger, the keys, the wheel and the controller, and a
  # choice that still fits the model after each one.
  oa_add_module_test(ui-brain-picker-input tests/input_test.cpp
    PRIVATE oa-ui-brain-picker oa-ui-kit oa-ui-picker-screen-test-checks oa-test-support oa-options)
  set_tests_properties(ui-brain-picker-input PROPERTIES TIMEOUT 60)

  # The screen at Compact, Regular and Large: parts inside the window, no two
  # controls meeting except a row and the list, the rows, the options, Tab's
  # order, the names, and the texts fitting.
  oa_add_module_test(ui-brain-picker-layout tests/layout_test.cpp
    PRIVATE oa-ui-brain-picker oa-ui-kit oa-ui-picker-screen-test-checks oa-test-support oa-options)
  set_tests_properties(ui-brain-picker-layout PROPERTIES TIMEOUT 60)

  # Each picture drawn twice in the installed game's fonts, byte for byte the
  # same and nothing outside the window; with --frames DIR it writes them.
  add_executable(oa-ui-brain-picker-draw-test tests/draw_test.cpp)
  target_link_libraries(oa-ui-brain-picker-draw-test PRIVATE oa-ui-brain-picker oa-ui-kit
    oa-ui-picker-screen-test-pictures oa-formats-hpi oa-test-game-data
    oa-test-support oa-options)
  oa_copy_text_fonts(oa-ui-brain-picker-draw-test
    "$<TARGET_FILE_DIR:oa-ui-brain-picker-draw-test>")
  oa_add_game_data_test(ui-brain-picker-draw-data oa-ui-brain-picker-draw-test --data
    "${PROJECT_SOURCE_DIR}/languages/interface.tdf")
  set_tests_properties(ui-brain-picker-draw-data PROPERTIES TIMEOUT 60)

  # "Load with the built-in player?": one missing brain and two, the buttons,
  # the texts fitting at every class, and a lookup that translates.
  oa_add_module_test(ui-brain-picker-prompts tests/prompts_test.cpp
    PRIVATE oa-ui-brain-picker oa-ui-kit oa-ui-picker-screen-test-checks oa-test-support)
  set_tests_properties(ui-brain-picker-prompts PROPERTIES TIMEOUT 30)
endif()
