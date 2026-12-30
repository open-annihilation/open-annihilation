# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-messages src/messages.cpp
  PUBLIC oa-core-types
  PRIVATE oa-base-geometry oa-base-text oa-options oa-data-defs)
if(BUILD_TESTING)
  oa_add_module_test(sim-messages tests/messages_test.cpp PRIVATE oa-sim-messages oa-options)
endif()
