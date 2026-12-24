# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms touch, gamepad and Steam Deck overlays for a battle.
add_library(oa-kingdoms-ui-touch src/touch.cpp)
add_library(oa::kingdoms::ui::touch ALIAS oa-kingdoms-ui-touch)
target_include_directories(oa-kingdoms-ui-touch PUBLIC include)
target_link_libraries(oa-kingdoms-ui-touch
  PUBLIC oa-ui-touch-hud oa-ui-pad-controls oa-ui-touch-gestures
  PRIVATE oa-data-languages oa-present-output oa-options)
target_compile_features(oa-kingdoms-ui-touch PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-touch-test tests/layouts_test.cpp)
  target_link_libraries(oa-kingdoms-ui-touch-test
    PRIVATE oa-kingdoms-ui-touch oa-test-support oa-options)
  oa_copy_text_fonts(oa-kingdoms-ui-touch-test "$<TARGET_FILE_DIR:oa-kingdoms-ui-touch-test>")
  add_test(NAME kingdoms-ui-touch-layouts COMMAND oa-kingdoms-ui-touch-test)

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
