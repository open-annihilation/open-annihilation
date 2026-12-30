# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The score report a Kingdoms online match sends when it ends.
oa_add_module_library(oa-boneyards-kingdoms-report STATIC src/report.cpp
  PUBLIC oa-kingdoms-app-extension
  PRIVATE oa-boneyards-reporter-shared oa-boneyards-client oa-kingdoms-core-game oa-options
    oa-netgame-match-records oa-kingdoms-netgame-match-status)

if(BUILD_TESTING)
  oa_add_module_test(boneyards-kingdoms-report tests/score_report_test.cpp
    PRIVATE oa-boneyards-kingdoms-report oa-boneyards-reporter-shared oa-boneyards-client
      oa-kingdoms-core-game oa-kingdoms-netgame-match-status oa-netgame-match-records
      oa-test-support oa-options)
  set_tests_properties(boneyards-kingdoms-report PROPERTIES TIMEOUT 60)
endif()
