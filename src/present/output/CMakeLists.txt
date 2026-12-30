# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Where a frame is drawn in the window.
add_library(oa-present-output src/output.cpp)
add_library(oa::present::output ALIAS oa-present-output)
target_include_directories(oa-present-output PUBLIC include)
target_link_libraries(oa-present-output PRIVATE oa-options)
target_compile_features(oa-present-output PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-present-output-test tests/output_test.cpp)
  target_link_libraries(oa-present-output-test PRIVATE oa-present-output oa-test-support oa-options)
  add_test(NAME present-output COMMAND oa-present-output-test)
endif()
