# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms definitions that belong to no other group. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-defs-misc src/misc.cpp)
add_library(oa::kingdoms::data::defs_misc ALIAS oa-kingdoms-data-defs-misc)
target_include_directories(oa-kingdoms-data-defs-misc PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-misc PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-misc PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-misc-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-misc-test PRIVATE oa-kingdoms-data-defs-misc oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-misc COMMAND oa-kingdoms-data-defs-misc-test)
endif()
