# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms visibility. No routine is declared yet.
add_library(oa-kingdoms-sim-visibility src/visibility.cpp)
add_library(oa::kingdoms::sim::visibility ALIAS oa-kingdoms-sim-visibility)
target_include_directories(oa-kingdoms-sim-visibility PUBLIC include)
target_link_libraries(oa-kingdoms-sim-visibility PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-visibility PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-visibility-test tests/visibility_test.cpp)
  target_link_libraries(oa-kingdoms-sim-visibility-test
    PRIVATE
      oa-kingdoms-sim-visibility
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-visibility COMMAND oa-kingdoms-sim-visibility-test)
endif()
