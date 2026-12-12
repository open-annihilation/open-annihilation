# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms screens that have no group yet. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-unclassified src/unclassified.cpp)
add_library(oa::kingdoms::ui::unclassified ALIAS oa-kingdoms-ui-unclassified)
target_include_directories(oa-kingdoms-ui-unclassified PUBLIC include)
target_link_libraries(oa-kingdoms-ui-unclassified PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-unclassified PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-unclassified-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-unclassified-test PRIVATE oa-kingdoms-ui-unclassified oa-test-support oa-options)
  add_test(NAME kingdoms-ui-unclassified COMMAND oa-kingdoms-ui-unclassified-test)
endif()
