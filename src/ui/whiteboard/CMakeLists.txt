# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The marks of ui.whiteboard: no game's records.
oa_add_module_library(oa-ui-whiteboard src/whiteboard.cpp)

if(BUILD_TESTING)
  oa_add_module_test(ui-whiteboard tests/whiteboard_test.cpp PRIVATE oa-ui-whiteboard oa-test-support)
endif()
