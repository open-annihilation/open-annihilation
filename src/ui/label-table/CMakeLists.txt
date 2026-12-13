# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Status-label table both games use: append, order by name, look up, and drop
# the live count. The record and the capacity are the caller's.
add_library(oa-ui-label-table INTERFACE)
add_library(oa::ui::label_table ALIAS oa-ui-label-table)
target_include_directories(oa-ui-label-table INTERFACE include)
target_compile_features(oa-ui-label-table INTERFACE cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-ui-label-table-test tests/label_table_test.cpp)
  target_link_libraries(oa-ui-label-table-test PRIVATE oa-ui-label-table oa-options)
  add_test(NAME ui-label-table COMMAND oa-ui-label-table-test)
endif()
