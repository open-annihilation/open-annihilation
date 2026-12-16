# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-particles-shared INTERFACE)
add_library(oa::sim::particles_shared ALIAS oa-sim-particles-shared)
target_include_directories(oa-sim-particles-shared INTERFACE include)
target_compile_features(oa-sim-particles-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-particles-shared INTERFACE oa-base-game-math oa::sim::particle_steps oa-options)

if(BUILD_TESTING)
  add_executable(oa-sim-particles-shared-test tests/particles_shared_test.cpp)
  target_link_libraries(oa-sim-particles-shared-test PRIVATE oa-sim-particles-shared oa-test-support)
  add_test(NAME sim-particles-shared COMMAND oa-sim-particles-shared-test)
endif()
