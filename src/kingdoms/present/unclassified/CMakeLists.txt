# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms drawing that has no group yet. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-unclassified src/unclassified.cpp)
add_library(oa::kingdoms::present::unclassified ALIAS oa-kingdoms-present-unclassified)
target_include_directories(oa-kingdoms-present-unclassified PUBLIC include)
target_link_libraries(oa-kingdoms-present-unclassified PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-unclassified PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-unclassified-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-unclassified-test PRIVATE oa-kingdoms-present-unclassified oa-test-support oa-options)
  add_test(NAME kingdoms-present-unclassified COMMAND oa-kingdoms-present-unclassified-test)
endif()
