# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms side of the online client. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-rover-kingdoms src/rover_kingdoms.cpp)
add_library(oa::boneyards::rover_kingdoms ALIAS oa-boneyards-rover-kingdoms)
target_include_directories(oa-boneyards-rover-kingdoms PUBLIC include)
target_link_libraries(oa-boneyards-rover-kingdoms PRIVATE oa-options)
target_compile_features(oa-boneyards-rover-kingdoms PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-rover-kingdoms-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-rover-kingdoms-test PRIVATE oa-boneyards-rover-kingdoms oa-test-support oa-options)
  add_test(NAME boneyards-rover-kingdoms COMMAND oa-boneyards-rover-kingdoms-test)
endif()
