# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Where a battle's message log starts and which lines it shows (ui.chat-layout).
oa_add_module_library(oa-ui-message-log src/message_log.cpp
  PUBLIC oa-ui-display-layout oa-data-mod-profile)

if(BUILD_TESTING)
  oa_add_module_test(ui-message-log tests/message_log_test.cpp
    PRIVATE oa-ui-message-log oa-test-support)
endif()
