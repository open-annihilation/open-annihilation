# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms message boxes.
oa_add_module_library(oa-kingdoms-ui-screens-dialogs src/dialogs.cpp
  PUBLIC oa-formats-gui oa-kingdoms-ui-frontend oa-kingdoms-ui-gui oa-kingdoms-data-languages
  PRIVATE oa-formats-hpi oa-kingdoms-present-core oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-screens-dialogs tests/dialogs_test.cpp
    PRIVATE oa-kingdoms-ui-screens-dialogs oa-formats-hpi oa-test-game-data oa-test-support
      oa-options)
  add_test(NAME kingdoms-ui-screens-dialogs-data COMMAND oa-kingdoms-ui-screens-dialogs-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-dialogs-data)
endif()
