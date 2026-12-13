# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Releases the lookup tables a display owns. The record type supplies the
# pointer slots; the caller supplies the flag word, the bits and whether a
# released slot is cleared.
add_library(oa-present-display-tables INTERFACE)
add_library(oa::present::display_tables ALIAS oa-present-display-tables)
target_include_directories(oa-present-display-tables INTERFACE include)
target_compile_features(oa-present-display-tables INTERFACE cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-present-display-tables-test tests/display_tables_test.cpp)
  target_link_libraries(oa-present-display-tables-test
    PRIVATE oa-present-display-tables oa-present oa-test-support oa-options)
  add_test(NAME present-display-tables COMMAND oa-present-display-tables-test)
  set_tests_properties(present-display-tables PROPERTIES TIMEOUT 60)
endif()
