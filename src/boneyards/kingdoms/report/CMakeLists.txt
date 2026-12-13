# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Reports a Kingdoms online match sends when it ends. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-report src/report.cpp)
add_library(oa::boneyards::kingdoms_report ALIAS oa-boneyards-kingdoms-report)
target_include_directories(oa-boneyards-kingdoms-report PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-report PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-report PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-report-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-report-test PRIVATE oa-boneyards-kingdoms-report oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-report COMMAND oa-boneyards-kingdoms-report-test)
endif()
