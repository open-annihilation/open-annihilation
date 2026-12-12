# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Reports a Kingdoms online match sends when it ends. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-report-kingdoms src/report_kingdoms.cpp)
add_library(oa::boneyards::report_kingdoms ALIAS oa-boneyards-report-kingdoms)
target_include_directories(oa-boneyards-report-kingdoms PUBLIC include)
target_link_libraries(oa-boneyards-report-kingdoms PRIVATE oa-options)
target_compile_features(oa-boneyards-report-kingdoms PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-report-kingdoms-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-report-kingdoms-test PRIVATE oa-boneyards-report-kingdoms oa-test-support oa-options)
  add_test(NAME boneyards-report-kingdoms COMMAND oa-boneyards-report-kingdoms-test)
endif()
