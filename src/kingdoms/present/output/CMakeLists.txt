# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A Kingdoms frame on its way to the window: a picture drawn
# into the frame, and the colours of the frame's samples.
add_library(oa-kingdoms-present-output src/output.cpp)
add_library(oa::kingdoms::present::output ALIAS oa-kingdoms-present-output)
target_include_directories(oa-kingdoms-present-output PUBLIC include)
target_link_libraries(oa-kingdoms-present-output PUBLIC oa-kingdoms-present-surface oa-kingdoms-present-core
  oa-present-output
  PRIVATE oa-present-drawing oa-options)
target_compile_features(oa-kingdoms-present-output PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-output-test tests/output_test.cpp)
  target_link_libraries(oa-kingdoms-present-output-test PRIVATE oa-kingdoms-present-output
    oa-test-support oa-options)
  add_test(NAME kingdoms-present-output COMMAND oa-kingdoms-present-output-test)
endif()
