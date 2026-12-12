# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The path from a prepared frame to the renderer that draws it.
add_library(oa-present-renderer src/renderer.cpp)
add_library(oa::present::renderer ALIAS oa-present-renderer)
target_include_directories(oa-present-renderer PUBLIC include)
target_link_libraries(oa-present-renderer PRIVATE oa-options)
target_compile_features(oa-present-renderer PUBLIC cxx_std_20)

if(BUILD_TESTING)
  # A picture that lacks a capability refuses the setting, and the classic
  # view is what draws. The engine's live picture does not claim
  # programmable materials.
  add_executable(oa-present-renderer-test tests/renderer_test.cpp)
  target_link_libraries(oa-present-renderer-test PRIVATE oa-present-renderer oa-test-support
    oa-options)
  add_test(NAME present-renderer COMMAND oa-present-renderer-test)
  set_tests_properties(present-renderer PROPERTIES TIMEOUT 60)
endif()
