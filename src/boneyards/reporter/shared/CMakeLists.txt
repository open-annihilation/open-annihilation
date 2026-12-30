# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The score report Kingdoms sends. Kingdoms supplies its own record.
oa_add_module_library(oa-boneyards-reporter-shared STATIC src/score_send.cpp
  PUBLIC oa-boneyards-client)

if(BUILD_TESTING)
  oa_add_module_test(boneyards-reporter-shared tests/score_send_test.cpp
    PRIVATE oa-boneyards-reporter-shared oa-boneyards-client oa-test-support oa-options)
  set_tests_properties(boneyards-reporter-shared PROPERTIES TIMEOUT 60)
endif()
