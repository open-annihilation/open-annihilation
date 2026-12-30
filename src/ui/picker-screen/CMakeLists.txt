# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# What the mutator picker and the brain picker have in common: the window,
# the parts their layouts are built from, what the pointer, the keys and the
# wheel do in the two panes and the drop-down, and an option with the values a
# number offers. It reads no file, clock, preference or network.
oa_add_module_library(oa-ui-picker-screen src/input.cpp src/layout.cpp src/option.cpp
  src/window.cpp
  PUBLIC oa-ui-kit oa-ui-library
  PRIVATE oa-base-game-math oa-formats-oamod oa-formats-oamut)

if(BUILD_TESTING)
  # The checks a layout and a question are held to, which the tests of both
  # pickers share.
  add_library(oa-ui-picker-screen-test-checks INTERFACE)
  add_library(oa::ui::picker_screen_test_checks ALIAS oa-ui-picker-screen-test-checks)
  target_include_directories(oa-ui-picker-screen-test-checks INTERFACE tests)
  target_link_libraries(oa-ui-picker-screen-test-checks INTERFACE oa-ui-picker-screen oa-ui-kit
    oa-formats-fnt oa-test-support)

  # The pictures of both draw tests. Each test links the libraries of
  # src/totala itself, since no library of a shared module may.
  add_library(oa-ui-picker-screen-test-pictures INTERFACE)
  add_library(oa::ui::picker_screen_test_pictures ALIAS oa-ui-picker-screen-test-pictures)
  target_link_libraries(oa-ui-picker-screen-test-pictures INTERFACE oa-ui-picker-screen-test-checks
    oa-data-languages oa-formats-png oa-platform-text-font)
endif()
