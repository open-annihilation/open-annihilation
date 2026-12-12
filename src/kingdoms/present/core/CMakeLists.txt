# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Drawing a Kingdoms battle. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-core src/core.cpp)
add_library(oa::kingdoms::present::core ALIAS oa-kingdoms-present-core)
target_include_directories(oa-kingdoms-present-core PUBLIC include)
target_link_libraries(oa-kingdoms-present-core PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-core PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-core-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-core-test PRIVATE oa-kingdoms-present-core oa-test-support oa-options)
  add_test(NAME kingdoms-present-core COMMAND oa-kingdoms-present-core-test)
endif()
