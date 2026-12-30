# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms screen shell: the main menu opened from a parsed screen.
oa_add_module_library(oa-kingdoms-ui-shell src/shell.cpp PUBLIC oa-formats-gui PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-shell tests/shell_test.cpp
    PRIVATE oa-kingdoms-ui-shell oa-test-support oa-options)

  oa_add_module_test(kingdoms-ui-shell-data tests/menu_data_test.cpp
    PRIVATE oa-kingdoms-ui-shell oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  oa_kingdoms_game_data_tests(kingdoms-ui-shell-data)
  set_tests_properties(kingdoms-ui-shell-data PROPERTIES TIMEOUT 180)
endif()
