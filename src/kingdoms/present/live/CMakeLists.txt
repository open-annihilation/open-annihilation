# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Enhanced Kingdoms graphics through the same lookup as the other game. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-live src/live.cpp)
add_library(oa::kingdoms::present::live ALIAS oa-kingdoms-present-live)
target_include_directories(oa-kingdoms-present-live PUBLIC include)
target_link_libraries(oa-kingdoms-present-live PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-live PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-live-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-live-test PRIVATE oa-kingdoms-present-live oa-test-support oa-options)
  add_test(NAME kingdoms-present-live COMMAND oa-kingdoms-present-live-test)
endif()
