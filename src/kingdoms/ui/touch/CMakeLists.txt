# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms touch, gamepad and Steam Deck overlays for a battle.
oa_add_module_library(oa-kingdoms-ui-touch src/touch.cpp
  PUBLIC oa-ui-touch-hud oa-ui-pad-controls oa-ui-touch-gestures
  PRIVATE oa-data-languages oa-present-output oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-touch-layouts tests/layouts_test.cpp
    PRIVATE oa-kingdoms-ui-touch oa-test-support oa-options)
  oa_copy_text_fonts(oa-kingdoms-ui-touch-layouts-test "$<TARGET_FILE_DIR:oa-kingdoms-ui-touch-layouts-test>")

  # Every word whole on the tablet, the phone and the pad's screen with its
  # order ring, in every language of the engine's own words, painted in the
  # bundled fonts.
  add_executable(oa-kingdoms-ui-touch-labels-test tests/labels_test.cpp)
  target_link_libraries(oa-kingdoms-ui-touch-labels-test
    PRIVATE oa-kingdoms-ui-touch oa-data-languages oa-test-support oa-options)
  oa_copy_text_fonts(oa-kingdoms-ui-touch-labels-test
    "$<TARGET_FILE_DIR:oa-kingdoms-ui-touch-labels-test>")
  add_test(NAME kingdoms-ui-touch-labels COMMAND oa-kingdoms-ui-touch-labels-test
    "${PROJECT_SOURCE_DIR}/languages/interface.tdf")
  set_tests_properties(kingdoms-ui-touch-labels PROPERTIES TIMEOUT 120)
endif()
