# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The shared list of a campaign's leading mission blocks.
add_library(oa-data-mission-table INTERFACE)
add_library(oa::data::mission_table ALIAS oa-data-mission-table)
target_include_directories(oa-data-mission-table INTERFACE include)
target_compile_features(oa-data-mission-table INTERFACE cxx_std_20)
target_link_libraries(oa-data-mission-table INTERFACE oa-formats-tdf oa-options)

if(BUILD_TESTING)
  add_executable(oa-data-mission-table-test tests/mission_table_test.cpp)
  target_link_libraries(oa-data-mission-table-test PRIVATE oa-data-mission-table oa-test-support)
  add_test(NAME data-mission-table COMMAND oa-data-mission-table-test)
endif()
