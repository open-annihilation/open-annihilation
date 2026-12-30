# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Painting for the touch controls' layer: RGBA rectangles, the controls'
# icon marks and their text (painter.hpp, docs/touch-controls.md), and
# the gamepad's button glyphs (pad_glyphs.hpp, docs/controllers.md).
oa_add_module_library(oa-ui-paint src/painter.cpp src/pad_glyphs.cpp)
# The text is drawn with the fonts that travel with the game.
target_link_libraries(oa-ui-paint PUBLIC oa-platform-text-font oa-ui-pad-controls PRIVATE oa-options)

if(BUILD_TESTING)
  # Rectangles clipped to the canvas, the icon marks and the text.
  oa_add_module_test(ui-paint tests/paint_test.cpp PRIVATE oa-ui-paint oa-test-support oa-options)
  # The text checks read the bundled fonts beside the test, as the game does.
  oa_copy_text_fonts(oa-ui-paint-test "$<TARGET_FILE_DIR:oa-ui-paint-test>")
endif()
