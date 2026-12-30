# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms screen widgets.
oa_add_module_library(oa-kingdoms-ui-gui
  src/anim_controls.cpp
  src/button_edit.cpp
  src/desktop_routing.cpp
  src/dialog.cpp
  src/gadget_panel.cpp
  src/text_ticker.cpp
  src/chat_popup.cpp
  src/room_lists.cpp
  src/controls.cpp
  src/window.cpp
  src/desktop_services.cpp
  src/anim_buttons.cpp
  src/gui_host.cpp
  src/gui_services.cpp
  src/list_edit.cpp
  src/panel_parts.cpp
  src/progress_group.cpp
  src/slider_list.cpp
  src/text_handler.cpp
  src/window_record.cpp
  PUBLIC oa-kingdoms-core-ui oa-formats-gui oa-kingdoms-core-unit oa-ui-toolkit
  PRIVATE oa-options oa-base-rand15 oa-base-game-math oa-base-text
    oa-kingdoms-data-tdf oa-kingdoms-present-core oa-kingdoms-present-palette oa-kingdoms-ui-text
    oa::sim::order_scheduler)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-gui-list-edit tests/list_edit_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-gui-panel-parts tests/panel_parts_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-gui-anim-buttons tests/anim_buttons_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-gui-popup tests/chat_popup_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)

  oa_add_module_test(kingdoms-ui-gui-room-lists tests/room_lists_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)

  # It compares with the online client's windows as well.
  oa_add_module_test(kingdoms-ui-gui-window tests/window_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options oa-boneyards-toolkit)

  oa_add_module_test(kingdoms-ui-gui-desktop-services tests/desktop_services_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-gui
    tests/gui_test.cpp
    tests/anim_controls_test.cpp
    tests/dialog_test.cpp
    tests/gui_services_test.cpp
    tests/progress_group_test.cpp
    tests/slider_list_test.cpp
    tests/text_handler_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options oa-boneyards-toolkit oa-kingdoms-ui-text)
  oa_add_module_test(kingdoms-ui-gui-runtime-14 tests/window_record_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-gui-runtime-22 tests/button_edit_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-gui-runtime-24 tests/gui_host_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-gui-gadget-panel tests/gadget_panel_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-gui-controls tests/controls_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-gui-ticker tests/text_ticker_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options oa-base-rand15)

  # The toolkit's shared bodies through the access over the core's records.
  oa_add_module_test(kingdoms-ui-gui-toolkit-access tests/toolkit_access_test.cpp
    PRIVATE oa-kingdoms-ui-gui oa-test-support)
endif()
