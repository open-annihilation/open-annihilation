# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms battle display.
oa_add_module_library(oa-kingdoms-ui-hud
  src/footprints.cpp
  src/commands.cpp
  src/unit_card.cpp
  src/radar_frame.cpp
  src/selection.cpp
  src/readout.cpp
  src/desktop.cpp
  src/battle_widgets.cpp
  src/chapter_minimap.cpp
  src/megamap.cpp
  src/messages.cpp
  src/order_marks.cpp
  src/radar.cpp
  src/radar_preview.cpp
  src/radar_setup.cpp
  src/radar_blips.cpp
  src/whiteboard.cpp
  PUBLIC oa-kingdoms-sim-visibility oa-kingdoms-sim-map oa-kingdoms-ui-gui oa::kingdoms::core::ui
    oa-kingdoms-core-combat oa-kingdoms-core-game oa-kingdoms-core-unit oa-kingdoms-present-palette
    oa-kingdoms-media-video oa-kingdoms-present-core oa-kingdoms-sim-orders oa-kingdoms-ui-text
    oa-kingdoms-sim-ai oa-kingdoms-sim-movement oa-kingdoms-sim-combat oa-kingdoms-ui-ingame-menus
    oa-kingdoms-ui-frontend oa-kingdoms-sim-core oa-data-save-bank oa-kingdoms-present-view
    oa-netgame-transport oa-present-shape-marks oa-present-colour-vision
    oa-present-drawing oa-ui-whiteboard oa-ui-message-log
  PRIVATE oa-kingdoms-data-languages oa-ui-order-marks oa-ui-range-rings
    oa-kingdoms-sim-construction oa-options oa-sim-selection-shared oa-base-game-math oa-base-text
    oa-base-bytes oa-base-rand15 oa-kingdoms-sim-economy oa-ui-traffic-readout oa-base-geometry)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-hud-order-marks tests/order_marks_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-ui-order-marks oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-radar-preview tests/radar_preview_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-radar-rectangles tests/radar_rectangles_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-radar-pictures tests/radar_pictures_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-radar-map tests/radar_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud tests/hud_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)

  add_library(oa-kingdoms-ui-hud-contour-cases INTERFACE)
  add_library(oa::kingdoms::ui::hud_contour_cases ALIAS oa-kingdoms-ui-hud-contour-cases)
  target_include_directories(oa-kingdoms-ui-hud-contour-cases INTERFACE tests)

  oa_add_module_test(kingdoms-ui-hud-footprints tests/footprints_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-kingdoms-ui-hud-contour-cases oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-commands tests/commands_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-base-rand15 oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-03 tests/unit_card_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-plates tests/radar_projection_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-radar tests/radar_frame_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-selection tests/selection_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-readout tests/readout_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-desktop tests/desktop_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-battle-widgets tests/battle_widgets_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-megamap tests/megamap_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-whiteboard tests/whiteboard_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-messages tests/messages_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-hud-radar-selection tests/radar_blips_test.cpp
    PRIVATE oa-kingdoms-ui-hud oa::kingdoms::sim::core oa::sim::selection_shared oa-test-support
      oa-options)
endif()
