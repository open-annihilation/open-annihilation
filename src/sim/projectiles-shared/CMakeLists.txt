# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-projectiles-shared INTERFACE)
add_library(oa::sim::projectiles_shared ALIAS oa-sim-projectiles-shared)
target_include_directories(oa-sim-projectiles-shared INTERFACE include)
target_compile_features(oa-sim-projectiles-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-projectiles-shared INTERFACE oa-base-game-math)

if(BUILD_TESTING)
  add_executable(oa-sim-projectiles-shared-test tests/area_blast_test.cpp)
  target_link_libraries(oa-sim-projectiles-shared-test PRIVATE oa-sim-projectiles-shared oa-test-support)
  add_test(NAME sim-projectiles-shared COMMAND oa-sim-projectiles-shared-test)
  add_executable(oa-sim-projectiles-shared-pool-test tests/shot_pool_test.cpp)
  target_link_libraries(oa-sim-projectiles-shared-pool-test
    PRIVATE oa-sim-projectiles-shared oa-test-support)
  add_test(NAME sim-projectiles-shared-pool COMMAND oa-sim-projectiles-shared-pool-test)
endif()
