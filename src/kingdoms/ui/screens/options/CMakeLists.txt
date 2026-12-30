# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-kingdoms-ui-screens-options src/options.cpp src/defaults.cpp
  PUBLIC oa-formats-hpi oa-formats-gui oa-kingdoms-platform oa-platform-display-modes
  PRIVATE oa-platform-shims oa-kingdoms-data-defs-misc oa-kingdoms-data-languages
    oa-kingdoms-ui-text oa-kingdoms-ui-gui oa-kingdoms-ui-frontend oa-options oa-base-text)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-screens-options tests/options_test.cpp
    PRIVATE oa-kingdoms-ui-screens-options oa-kingdoms-data-languages oa-kingdoms-ui-frontend
      oa-kingdoms-ui-ingame-menus oa-test-game-data oa-test-support oa-options)
  target_include_directories(oa-kingdoms-ui-screens-options-test PRIVATE src)
  add_test(NAME kingdoms-ui-screens-options-data COMMAND oa-kingdoms-ui-screens-options-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-options-data)
endif()
