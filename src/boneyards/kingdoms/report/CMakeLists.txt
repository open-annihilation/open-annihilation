# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The score report a Kingdoms online match sends when it ends.
add_library(oa-boneyards-kingdoms-report STATIC src/report.cpp)
add_library(oa::boneyards::kingdoms_report ALIAS oa-boneyards-kingdoms-report)
target_include_directories(oa-boneyards-kingdoms-report PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-report
  PUBLIC oa-kingdoms-app-extension
  PRIVATE oa-boneyards-reporter-shared oa-boneyards-client oa-kingdoms-core-game oa-options
    oa-netgame-match-records oa-kingdoms-netgame-match-status)
target_compile_features(oa-boneyards-kingdoms-report PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-report-test tests/score_report_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-report-test
    PRIVATE oa-boneyards-kingdoms-report oa-boneyards-reporter-shared oa-boneyards-client
      oa-kingdoms-core-game oa-kingdoms-netgame-match-status oa-netgame-match-records
      oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-report COMMAND oa-boneyards-kingdoms-report-test)
  set_tests_properties(boneyards-kingdoms-report PROPERTIES TIMEOUT 60)
endif()
