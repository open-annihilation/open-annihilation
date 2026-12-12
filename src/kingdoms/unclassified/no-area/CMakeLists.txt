# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms behaviour that has no group yet. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-unclassified-no-area src/no_area.cpp)
add_library(oa::kingdoms::unclassified::no_area ALIAS oa-kingdoms-unclassified-no-area)
target_include_directories(oa-kingdoms-unclassified-no-area PUBLIC include)
target_link_libraries(oa-kingdoms-unclassified-no-area PRIVATE oa-options)
target_compile_features(oa-kingdoms-unclassified-no-area PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-unclassified-no-area-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-unclassified-no-area-test PRIVATE oa-kingdoms-unclassified-no-area oa-test-support oa-options)
  add_test(NAME kingdoms-unclassified-no-area COMMAND oa-kingdoms-unclassified-no-area-test)
endif()
