# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms screen widgets. Each part registers the routines that have no body yet.
add_library(oa-kingdoms-ui-gui
  src/anim_buttons.cpp
  src/anim_controls.cpp
  src/button_edit.cpp
  src/gui-runtime-22.cpp
  src/check_box.cpp
  src/child_visibility.cpp
  src/controls.cpp
  src/desktop_buttons.cpp
  src/desktop_routing.cpp
  src/dialog.cpp
  src/gadget_panel.cpp
  src/grid_page.cpp
  src/gui-runtime-23.cpp
  src/gui-runtime-02.cpp
  src/gui-runtime-01.cpp
  src/gui-runtime-04.cpp
  src/gui-runtime-12.cpp
  src/gui-runtime-09.cpp
  src/gui-runtime-06.cpp
  src/gui-runtime-07.cpp
  src/gui-runtime-13.cpp
  src/gui-runtime-17.cpp
  src/gui-runtime-18.cpp
  src/gui-runtime-24.cpp
  src/gui_host.cpp
  src/gui_services.cpp
  src/item_page_state.cpp
  src/list_edit.cpp
  src/panel_parts.cpp
  src/progress_group.cpp
  src/slider_list.cpp
  src/gui-runtime-21.cpp
  src/widget_stream_load.cpp
  src/window.cpp
  src/window_record.cpp
  src/gui-runtime-14.cpp)
add_library(oa::kingdoms::ui::gui ALIAS oa-kingdoms-ui-gui)
target_include_directories(oa-kingdoms-ui-gui PUBLIC include)
target_link_libraries(oa-kingdoms-ui-gui PRIVATE oa-options oa-boneyards-toolkit oa-base-rand15)
# The public ToolkitAccess header includes the toolkit's routing and window operations.
target_link_libraries(oa-kingdoms-ui-gui INTERFACE oa-boneyards-toolkit)
target_link_libraries(oa-kingdoms-ui-gui PUBLIC oa-kingdoms-core-ui oa-formats-gui PRIVATE oa-base-game-math)
target_link_libraries(oa-kingdoms-ui-gui PRIVATE oa-base-text oa-kingdoms-data-tdf)
target_link_libraries(oa-kingdoms-ui-gui PRIVATE oa-kingdoms-present-core oa-kingdoms-present-palette)
target_link_libraries(oa-kingdoms-ui-gui PRIVATE oa-kingdoms-ui-text oa::sim::order_scheduler)
target_link_libraries(oa-kingdoms-ui-gui PUBLIC oa-kingdoms-core-unit)
target_compile_features(oa-kingdoms-ui-gui PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-gui-list-edit-test tests/gui-runtime-17_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-list-edit-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui-list-edit COMMAND oa-kingdoms-ui-gui-list-edit-test)

  add_executable(oa-kingdoms-ui-gui-panel-parts-test tests/panel_parts_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-panel-parts-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui-panel-parts COMMAND oa-kingdoms-ui-gui-panel-parts-test)

  add_executable(oa-kingdoms-ui-gui-anim-buttons-test tests/gui-runtime-13_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-anim-buttons-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options oa-boneyards-toolkit)
  add_test(NAME kingdoms-ui-gui-anim-buttons COMMAND oa-kingdoms-ui-gui-anim-buttons-test)

  add_executable(oa-kingdoms-ui-gui-popup-test tests/gui-runtime-04_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-popup-test PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui-popup COMMAND oa-kingdoms-ui-gui-popup-test)

  add_executable(oa-kingdoms-ui-gui-room-lists-test tests/gui-runtime-12_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-room-lists-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options oa-boneyards-toolkit)
  target_compile_definitions(oa-kingdoms-ui-gui-room-lists-test
    PRIVATE OA_GUI_TOOLKIT_TESTS=1)
  add_test(NAME kingdoms-ui-gui-room-lists COMMAND oa-kingdoms-ui-gui-room-lists-test)

  add_executable(oa-kingdoms-ui-gui-window-test tests/gui-runtime-06_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-window-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  # The root adds the desktop toolkit after the game modules.
  if(TARGET oa-game AND (NOT DEFINED OA_BONEYARDS OR OA_BONEYARDS)
      AND NOT OA_WINDOWS_95 AND NOT CMAKE_SYSTEM_NAME MATCHES "^(iOS|Android)$")
    target_link_libraries(oa-kingdoms-ui-gui-window-test PRIVATE oa-boneyards-toolkit)
    target_compile_definitions(oa-kingdoms-ui-gui-window-test PRIVATE OA_GUI_TOOLKIT_TESTS=1)
  else()
    target_compile_definitions(oa-kingdoms-ui-gui-window-test PRIVATE OA_GUI_TOOLKIT_TESTS=0)
  endif()
  add_test(NAME kingdoms-ui-gui-window COMMAND oa-kingdoms-ui-gui-window-test)

  add_executable(oa-kingdoms-ui-gui-desktop-services-test tests/gui-runtime-07_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-desktop-services-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui-desktop-services COMMAND oa-kingdoms-ui-gui-desktop-services-test)

  add_executable(oa-kingdoms-ui-gui-test
  tests/gui_test.cpp
  tests/anim_buttons_test.cpp
  tests/anim_controls_test.cpp
  tests/button_edit_test.cpp
  tests/check_box_test.cpp
  tests/child_visibility_test.cpp
  tests/controls_test.cpp
  tests/desktop_buttons_test.cpp
  tests/dialog_test.cpp
  tests/gadget_panel_test.cpp
  tests/grid_page_test.cpp
  tests/gui_host_test.cpp
  tests/gui_services_test.cpp
  tests/item_page_state_test.cpp
  tests/list_edit_test.cpp
  tests/progress_group_test.cpp
  tests/slider_list_test.cpp
  tests/gui-runtime-21_test.cpp
  tests/widget_stream_load_test.cpp
  tests/window_test.cpp
  tests/window_record_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  target_link_libraries(oa-kingdoms-ui-gui-test PRIVATE oa-boneyards-toolkit)
  target_link_libraries(oa-kingdoms-ui-gui-test PRIVATE oa-kingdoms-ui-text)
  add_test(NAME kingdoms-ui-gui COMMAND oa-kingdoms-ui-gui-test)

  add_executable(oa-kingdoms-ui-gui-runtime-14-test tests/gui-runtime-14_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-runtime-14-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui-runtime-14 COMMAND oa-kingdoms-ui-gui-runtime-14-test)

  add_executable(oa-kingdoms-ui-gui-runtime-22-test tests/gui-runtime-22_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-runtime-22-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options oa-boneyards-toolkit)
  add_test(NAME kingdoms-ui-gui-runtime-22 COMMAND oa-kingdoms-ui-gui-runtime-22-test)

  add_executable(oa-kingdoms-ui-gui-runtime-24-test tests/gui-runtime-24_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-runtime-24-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui-runtime-24 COMMAND oa-kingdoms-ui-gui-runtime-24-test)

  add_executable(oa-kingdoms-ui-gui-gadget-panel-test tests/gui-runtime-16_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-gadget-panel-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options oa-boneyards-toolkit)
  add_test(NAME kingdoms-ui-gui-gadget-panel COMMAND oa-kingdoms-ui-gui-gadget-panel-test)

  add_executable(oa-kingdoms-ui-gui-controls-test tests/gui-runtime-09_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-controls-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui-controls COMMAND oa-kingdoms-ui-gui-controls-test)

  add_executable(oa-kingdoms-ui-gui-ticker-test tests/gui-runtime-02_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-ticker-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options oa-boneyards-toolkit
            oa-base-rand15)
  add_test(NAME kingdoms-ui-gui-ticker COMMAND oa-kingdoms-ui-gui-ticker-test)

  # The toolkit's shared bodies through the access over the core's records.
  add_executable(oa-kingdoms-ui-gui-toolkit-access-test tests/toolkit_access_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-toolkit-access-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-boneyards-toolkit)
  add_test(NAME kingdoms-ui-gui-toolkit-access COMMAND oa-kingdoms-ui-gui-toolkit-access-test)

  add_executable(oa-kingdoms-ui-gui-widgets-test tests/gui-runtime-01_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-widgets-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui-widgets COMMAND oa-kingdoms-ui-gui-widgets-test)

  add_executable(oa-kingdoms-ui-gui-grid-page-test tests/gui-runtime-23_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-grid-page-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options oa-boneyards-toolkit)
  add_test(NAME kingdoms-ui-gui-grid-page COMMAND oa-kingdoms-ui-gui-grid-page-test)

  add_executable(oa-kingdoms-ui-gui-check-box-test tests/gui-runtime-18_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-check-box-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui-check-box COMMAND oa-kingdoms-ui-gui-check-box-test)
endif()
