# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-projectiles-shared INTERFACE)
add_library(oa::sim::projectiles_shared ALIAS oa-sim-projectiles-shared)
target_include_directories(oa-sim-projectiles-shared INTERFACE include)
target_compile_features(oa-sim-projectiles-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-projectiles-shared INTERFACE oa-base-game-math)

if(BUILD_TESTING)
  oa_add_module_test(sim-projectiles-shared tests/area_blast_test.cpp
    PRIVATE oa-sim-projectiles-shared oa-test-support)
  oa_add_module_test(sim-projectiles-shared-pool tests/shot_pool_test.cpp
    PRIVATE oa-sim-projectiles-shared oa-test-support)
endif()
