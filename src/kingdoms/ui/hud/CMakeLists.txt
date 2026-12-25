# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms battle display. Each part registers the routines that have no body yet.
add_library(oa-kingdoms-ui-hud
  src/footprints.cpp
  src/commands.cpp
  src/unit_card.cpp
  src/ui-hud-03.cpp
  src/plates.cpp
  src/ui-hud-06.cpp
  src/ui-hud-07.cpp
  src/readout.cpp
  src/desktop.cpp
  src/battle_widgets.cpp
  src/chapter_minimap.cpp
  src/messages.cpp
  src/order_marks.cpp
  src/playfield.cpp
  src/radar.cpp
  src/radar_preview.cpp
  src/radar_setup.cpp
  src/ui-hud-14.cpp)
add_library(oa::kingdoms::ui::hud ALIAS oa-kingdoms-ui-hud)
target_include_directories(oa-kingdoms-ui-hud PUBLIC include)
target_link_libraries(oa-kingdoms-ui-hud
  PUBLIC oa-kingdoms-sim-visibility oa-kingdoms-sim-map oa-kingdoms-ui-gui oa::kingdoms::core::ui
     oa-kingdoms-core-combat oa-kingdoms-core-game oa-kingdoms-core-unit
    oa-kingdoms-present-palette
    oa-kingdoms-media-video oa-kingdoms-present-core oa-kingdoms-sim-orders oa-kingdoms-ui-text
    oa-kingdoms-sim-ai oa-kingdoms-sim-movement oa-kingdoms-sim-combat oa-kingdoms-sim-visibility
    oa-kingdoms-ui-ingame-menus oa-kingdoms-ui-frontend oa-kingdoms-sim-core oa-data-save-bank
    oa-kingdoms-present-view oa-netgame-transport
  PRIVATE oa-ui-order-marks oa-ui-range-rings oa-kingdoms-sim-construction oa-options oa-sim-selection-shared oa-base-game-math oa-base-text oa-base-bytes oa-base-rand15
    oa-kingdoms-sim-economy oa-ui-traffic-readout oa-present-drawing oa-base-geometry)
target_compile_features(oa-kingdoms-ui-hud PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-hud-order-marks-test tests/order_marks_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-order-marks-test
    PRIVATE oa-kingdoms-ui-hud oa-ui-order-marks oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-order-marks COMMAND oa-kingdoms-ui-hud-order-marks-test)

  add_executable(oa-kingdoms-ui-hud-radar-preview-test tests/radar_preview_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-radar-preview-test PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-radar-preview COMMAND oa-kingdoms-ui-hud-radar-preview-test)

  add_executable(oa-kingdoms-ui-hud-radar-rectangles-test tests/radar_rectangles_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-radar-rectangles-test PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-radar-rectangles COMMAND oa-kingdoms-ui-hud-radar-rectangles-test)

  add_executable(oa-kingdoms-ui-hud-radar-pictures-test tests/radar_pictures_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-radar-pictures-test PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-radar-pictures COMMAND oa-kingdoms-ui-hud-radar-pictures-test)

  add_executable(oa-kingdoms-ui-hud-radar-map-test tests/radar_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-radar-map-test PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-radar-map COMMAND oa-kingdoms-ui-hud-radar-map-test)

  add_executable(oa-kingdoms-ui-hud-test tests/hud_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud COMMAND oa-kingdoms-ui-hud-test)

  add_library(oa-kingdoms-ui-hud-contour-cases INTERFACE)
  add_library(oa::kingdoms::ui::hud_contour_cases ALIAS oa-kingdoms-ui-hud-contour-cases)
  target_include_directories(oa-kingdoms-ui-hud-contour-cases INTERFACE tests)

  add_executable(oa-kingdoms-ui-hud-footprints-test tests/footprints_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-footprints-test
    PRIVATE oa-kingdoms-ui-hud oa-kingdoms-ui-hud-contour-cases oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-footprints COMMAND oa-kingdoms-ui-hud-footprints-test)
  add_executable(oa-kingdoms-ui-hud-commands-test tests/commands_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-commands-test
    PRIVATE oa-kingdoms-ui-hud oa-base-rand15 oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-commands COMMAND oa-kingdoms-ui-hud-commands-test)
  add_executable(oa-kingdoms-ui-hud-unit_card-test tests/unit_card_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-unit_card-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-unit-card COMMAND oa-kingdoms-ui-hud-unit_card-test)
  add_executable(oa-kingdoms-ui-hud-03-test tests/ui-hud-03_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-03-test PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-03 COMMAND oa-kingdoms-ui-hud-03-test)
  add_executable(oa-kingdoms-ui-hud-plates-test tests/plates_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-plates-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-plates COMMAND oa-kingdoms-ui-hud-plates-test)
  add_executable(oa-kingdoms-ui-hud-radar-test tests/ui-hud-06_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-radar-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-radar COMMAND oa-kingdoms-ui-hud-radar-test)
  add_executable(oa-kingdoms-ui-hud-selection-test tests/ui-hud-07_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-selection-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-selection COMMAND oa-kingdoms-ui-hud-selection-test)
  add_executable(oa-kingdoms-ui-hud-readout-test tests/readout_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-readout-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-readout COMMAND oa-kingdoms-ui-hud-readout-test)
  add_executable(oa-kingdoms-ui-hud-desktop-test tests/desktop_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-desktop-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-desktop COMMAND oa-kingdoms-ui-hud-desktop-test)
  add_executable(oa-kingdoms-ui-hud-battle_widgets-test tests/battle_widgets_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-battle_widgets-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-battle-widgets COMMAND oa-kingdoms-ui-hud-battle_widgets-test)
  add_executable(oa-kingdoms-ui-hud-messages-test tests/messages_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-messages-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-messages COMMAND oa-kingdoms-ui-hud-messages-test)
  add_executable(oa-kingdoms-ui-hud-playfield-test tests/playfield_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-playfield-test
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-playfield COMMAND oa-kingdoms-ui-hud-playfield-test)
  add_executable(oa-kingdoms-ui-hud-14-test tests/ui-hud-14_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-14-test PRIVATE
    oa-kingdoms-ui-hud oa::kingdoms::sim::core oa::sim::selection_shared oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud-radar-selection COMMAND oa-kingdoms-ui-hud-14-test)
endif()
