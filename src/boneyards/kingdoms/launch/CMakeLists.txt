# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Starting a Kingdoms online session from the War Room. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-launch src/launch.cpp)
add_library(oa::boneyards::kingdoms_launch ALIAS oa-boneyards-kingdoms-launch)
target_include_directories(oa-boneyards-kingdoms-launch PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-launch PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-launch PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-launch-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-launch-test PRIVATE oa-boneyards-kingdoms-launch oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-launch COMMAND oa-boneyards-kingdoms-launch-test)
endif()
