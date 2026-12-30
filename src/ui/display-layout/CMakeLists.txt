# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Where the game's 640x480 frame sits in a window of another size: a header
# the app and its checks share.
add_library(oa-ui-display-layout INTERFACE)
add_library(oa::ui::display_layout ALIAS oa-ui-display-layout)
target_include_directories(oa-ui-display-layout INTERFACE include)
target_compile_features(oa-ui-display-layout INTERFACE cxx_std_20)

if(BUILD_TESTING)
  # The side column fitted to its tallest page, and points mapped through it.
  oa_add_module_test(ui-display-layout tests/display_layout_test.cpp
    PRIVATE oa-ui-display-layout oa-test-support)
endif()
