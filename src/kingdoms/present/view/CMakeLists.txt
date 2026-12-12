# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms camera and what it shows. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-view src/view.cpp)
add_library(oa::kingdoms::present::view ALIAS oa-kingdoms-present-view)
target_include_directories(oa-kingdoms-present-view PUBLIC include)
target_link_libraries(oa-kingdoms-present-view PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-view PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-view-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-view-test PRIVATE oa-kingdoms-present-view oa-test-support oa-options)
  add_test(NAME kingdoms-present-view COMMAND oa-kingdoms-present-view-test)
endif()
