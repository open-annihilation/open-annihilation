# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms data that has no group yet. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-unclassified src/unclassified.cpp)
add_library(oa::kingdoms::data::unclassified ALIAS oa-kingdoms-data-unclassified)
target_include_directories(oa-kingdoms-data-unclassified PUBLIC include)
target_link_libraries(oa-kingdoms-data-unclassified PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-unclassified PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-unclassified-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-unclassified-test PRIVATE oa-kingdoms-data-unclassified oa-test-support oa-options)
  add_test(NAME kingdoms-data-unclassified COMMAND oa-kingdoms-data-unclassified-test)
endif()
