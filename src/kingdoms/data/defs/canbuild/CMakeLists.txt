# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# What each Kingdoms unit is allowed to build. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-defs-canbuild src/canbuild.cpp)
add_library(oa::kingdoms::data::defs_canbuild ALIAS oa-kingdoms-data-defs-canbuild)
target_include_directories(oa-kingdoms-data-defs-canbuild PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-canbuild PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-canbuild PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-canbuild-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-canbuild-test PRIVATE oa-kingdoms-data-defs-canbuild oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-canbuild COMMAND oa-kingdoms-data-defs-canbuild-test)
endif()
