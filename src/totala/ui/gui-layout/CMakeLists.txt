# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_ui_gui_layout LANGUAGES CXX)

include(CTest)

oa_add_module_library(oa-ui-gui-layout src/gui_layout.cpp src/gadget_record.cpp
  PRIVATE oa-data-languages oa-base-text oa-formats-tdf)
if(TARGET oa-options)
  target_link_libraries(oa-ui-gui-layout PUBLIC oa-options)
endif()

if(BUILD_TESTING)
  oa_add_module_test(gui-layout tests/gui_layout_test.cpp PRIVATE oa-ui-gui-layout)

  # Inside the engine, which provides the archive reader and the game-data
  # helper: the gadget table, and every GUI file of the installed game loaded
  # into it.
  if(COMMAND oa_add_game_data_test)
    oa_add_module_test(gui-gadget-record tests/gadget_record_test.cpp
      PRIVATE oa-ui-gui-layout oa-formats-hpi oa-test-game-data)
    oa_add_game_data_test(gui-gadget-record-data oa-gui-gadget-record-test --data)
  endif()

  add_executable(oa-gui-layout-inspect EXCLUDE_FROM_ALL tools/inspect.cpp)
  target_link_libraries(oa-gui-layout-inspect PRIVATE oa-ui-gui-layout oa-platform-shims)
endif()
