# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The fallback cursor and the ring of posted interface events.
add_library(oa-kingdoms-ui-input src/posted.cpp)
add_library(oa::kingdoms::ui::input ALIAS oa-kingdoms-ui-input)
target_include_directories(oa-kingdoms-ui-input PUBLIC include)
target_link_libraries(oa-kingdoms-ui-input PUBLIC oa::kingdoms::core::ui PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-input PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-input-cursor-test tests/cursor_test.cpp)
  target_link_libraries(
    oa-kingdoms-ui-input-cursor-test PRIVATE oa-kingdoms-ui-input oa-test-support oa-options)
  add_test(NAME kingdoms-ui-input-cursor COMMAND oa-kingdoms-ui-input-cursor-test)

  add_executable(oa-kingdoms-ui-input-posted-test tests/posted_test.cpp)
  target_link_libraries(
    oa-kingdoms-ui-input-posted-test PRIVATE oa-kingdoms-ui-input oa-test-support oa-options)
  add_test(NAME kingdoms-ui-input-posted COMMAND oa-kingdoms-ui-input-posted-test)
endif()
