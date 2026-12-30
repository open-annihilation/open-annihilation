# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The photo panel: chips, folding sections, guides and the toast. It reads
# no file, clock, preference or match. The application fills the model.
oa_add_module_library(oa-ui-photo-panel src/crop.cpp src/draw.cpp src/input.cpp src/layout.cpp
  PUBLIC oa-ui-kit oa-ui-screen-registry)

if(BUILD_TESTING)
  # The window at each size and class, both looks, and the three visits.
  oa_add_module_test(ui-photo-panel-layout tests/layout_test.cpp
    PRIVATE oa-ui-photo-panel oa-ui-kit oa-platform-text-font oa-test-support)
  oa_copy_text_fonts(oa-ui-photo-panel-layout-test
    "$<TARGET_FILE_DIR:oa-ui-photo-panel-layout-test>")
  set_tests_properties(ui-photo-panel-layout PROPERTIES TIMEOUT 60)

  # A crop's shape, and the guide after the one showing.
  oa_add_module_test(ui-photo-panel-crop tests/crop_test.cpp
    PRIVATE oa-ui-photo-panel oa-test-support)
  set_tests_properties(ui-photo-panel-crop PROPERTIES TIMEOUT 30)

  # Tab shows the ring. Arrows and Return do not, until it shows.
  oa_add_module_test(ui-photo-panel-input tests/input_test.cpp
    PRIVATE oa-ui-photo-panel oa-ui-kit oa-test-support)
  set_tests_properties(ui-photo-panel-input PROPERTIES TIMEOUT 30)

  # The panel in the three states at the three sizes, in both looks.
  oa_add_module_test(ui-photo-panel-draw tests/draw_test.cpp
    PRIVATE oa-ui-photo-panel oa-ui-kit oa-base-sha256 oa-data-languages oa-formats-png
      oa-formats-hpi oa-platform-text-font oa-test-game-data oa-test-support)
  target_compile_definitions(oa-ui-photo-panel-draw-test PRIVATE
    OA_PHOTO_PANEL_FRAMES="${PROJECT_SOURCE_DIR}/src/ui/photo-panel/tests/frames.txt")
  oa_copy_text_fonts(oa-ui-photo-panel-draw-test "$<TARGET_FILE_DIR:oa-ui-photo-panel-draw-test>")
  set_tests_properties(ui-photo-panel-draw PROPERTIES TIMEOUT 120)
  oa_add_game_data_test(ui-photo-panel-draw-data oa-ui-photo-panel-draw-test --data)
  set_tests_properties(ui-photo-panel-draw-data PROPERTIES TIMEOUT 120)
endif()
