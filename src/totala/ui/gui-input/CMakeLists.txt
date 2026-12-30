# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_ui_gui_input LANGUAGES CXX)

include(CTest)

oa_add_module_library(oa-ui-gui-input
  src/gui_input.cpp
  src/gadget_state.cpp
  src/gadget_pointer.cpp
  src/gadget_update.cpp
  src/gadget_cursor.cpp
  src/scroll_bar.cpp
  src/tab_order.cpp
  PUBLIC oa-ui-gui-layout oa-ui-key-bindings oa-sim-sprite-animation
  PRIVATE oa-base-game-math oa-base-text)
if(TARGET oa-options)
  target_link_libraries(oa-ui-gui-input PUBLIC oa-options)
endif()

if(BUILD_TESTING)
  oa_add_module_test(gui-input tests/gui_input_test.cpp
    PRIVATE oa-ui-gui-input oa-formats-hpi oa-test-game-data)
  # SPEEDS.GUI from the installed game.
  oa_add_game_data_test(gui-input-data oa-gui-input-test --data)

  oa_add_module_test(gui-gadget-panel tests/gadget_panel_test.cpp
    PRIVATE oa-ui-gui-input oa-base-game-math)
  oa_add_module_test(gui-scroll-bar tests/scroll_bar_test.cpp PRIVATE oa-ui-gui-input)
endif()
