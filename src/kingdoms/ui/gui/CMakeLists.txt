# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms screen widgets. Each part registers the routines that have no body yet.
add_library(oa-kingdoms-ui-gui
  src/widget_draw.cpp
  src/text_ticker.cpp
  src/chat_popup.cpp
  src/anim_controls.cpp
  src/window.cpp
  src/slider_list.cpp
  src/controls.cpp
  src/item_page_state.cpp
  src/child_visibility.cpp)
add_library(oa::kingdoms::ui::gui ALIAS oa-kingdoms-ui-gui)
target_include_directories(oa-kingdoms-ui-gui PUBLIC include)
target_link_libraries(oa-kingdoms-ui-gui PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-gui PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-gui-test
  tests/gui_test.cpp
  tests/widget_draw_test.cpp
  tests/text_ticker_test.cpp
  tests/chat_popup_test.cpp
  tests/anim_controls_test.cpp
  tests/window_test.cpp
  tests/slider_list_test.cpp
  tests/controls_test.cpp
  tests/item_page_state_test.cpp
  tests/child_visibility_test.cpp)
  target_link_libraries(oa-kingdoms-ui-gui-test
    PRIVATE oa-kingdoms-ui-gui oa-test-support oa-options)
  add_test(NAME kingdoms-ui-gui COMMAND oa-kingdoms-ui-gui-test)
endif()
