# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A headless match between two brains: the seats the command names, when the
# match ends, and the lines it prints. The printers hold no Total Annihilation
# types, so Kingdoms links this library directly.
oa_add_module_library(oa-app-brain-match src/brain_match.cpp src/brain_notice.cpp
  PRIVATE oa-data-languages oa-formats-oabrain oa-sim-brains oa-options)

if(BUILD_TESTING)
  oa_add_module_test(app-brain-match tests/brain_match_test.cpp
    PRIVATE oa-app-brain-match oa-test-support oa-options)
  set_tests_properties(app-brain-match PROPERTIES TIMEOUT 30)
endif()
