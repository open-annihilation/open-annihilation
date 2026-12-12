# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Starting a Kingdoms online session from the War Room. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-launch-kingdoms src/launch_kingdoms.cpp)
add_library(oa::boneyards::launch_kingdoms ALIAS oa-boneyards-launch-kingdoms)
target_include_directories(oa-boneyards-launch-kingdoms PUBLIC include)
target_link_libraries(oa-boneyards-launch-kingdoms PRIVATE oa-options)
target_compile_features(oa-boneyards-launch-kingdoms PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-launch-kingdoms-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-launch-kingdoms-test PRIVATE oa-boneyards-launch-kingdoms oa-test-support oa-options)
  add_test(NAME boneyards-launch-kingdoms COMMAND oa-boneyards-launch-kingdoms-test)
endif()
