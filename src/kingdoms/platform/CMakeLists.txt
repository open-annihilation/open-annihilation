# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms services the game asks of the machine it runs on: its options,
# the performance counter, and the log lines that stand in for its error
# log, assert and memory windows, and its debug helper.
add_library(oa-kingdoms-platform src/clock.cpp src/options.cpp src/reports.cpp)
add_library(oa::kingdoms::platform ALIAS oa-kingdoms-platform)
target_include_directories(oa-kingdoms-platform PUBLIC include)
target_link_libraries(oa-kingdoms-platform PUBLIC oa-platform-shims oa-kingdoms-core-game)
target_link_libraries(oa-kingdoms-platform PRIVATE oa-options oa-base-text)
target_compile_features(oa-kingdoms-platform PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-platform-test tests/platform_test.cpp)
  target_link_libraries(
    oa-kingdoms-platform-test PRIVATE oa-kingdoms-platform oa-test-support oa-options
  )
  add_test(NAME kingdoms-platform COMMAND oa-kingdoms-platform-test)
endif()
