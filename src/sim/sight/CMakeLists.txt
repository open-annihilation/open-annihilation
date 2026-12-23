# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-sight INTERFACE)
add_library(oa::sim::sight ALIAS oa-sim-sight)
target_include_directories(oa-sim-sight INTERFACE include)
target_compile_features(oa-sim-sight INTERFACE cxx_std_20)
target_link_libraries(oa-sim-sight INTERFACE oa-base-game-math)

if(BUILD_TESTING)
  add_executable(oa-sim-sight-test tests/sight_test.cpp)
  target_link_libraries(oa-sim-sight-test PRIVATE oa-sim-sight oa-test-support oa-options)
  add_test(NAME sim-sight COMMAND oa-sim-sight-test)
endif()
