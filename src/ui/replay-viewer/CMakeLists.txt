# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The replay playback bar: its layout, its hit tests, the game time it writes
# and when it hides (replay_viewer.hpp).
oa_add_module_library(oa-ui-replay-viewer src/replay_viewer.cpp
  PUBLIC oa-ui-kit
  PRIVATE oa-data-languages)

if(OA_BUILD_PLATFORM)
  target_link_libraries(oa-ui-replay-viewer PUBLIC oa-ui-oa-layer)
endif()

if(BUILD_TESTING)
  # The bar at 640x480, 1280x720 and 1920x1080, marker hit areas, the time
  # text, the hide and pin timing, and a drawing of the bar and both cards
  # whose buttons and cards are filled across their whole rectangles, with
  # each icon button's mark in its square.
  oa_add_module_test(ui-replay-viewer tests/replay_viewer_test.cpp
    PRIVATE oa-ui-replay-viewer oa-ui-paint oa-test-support)
  oa_copy_text_fonts(oa-ui-replay-viewer-test "$<TARGET_FILE_DIR:oa-ui-replay-viewer-test>")
endif()
