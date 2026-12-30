# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_sprite_animation LANGUAGES CXX)

include(CTest)

oa_add_module_library(oa-sim-sprite-animation src/animation.cpp PUBLIC oa-formats-gaf)
if(TARGET oa-options)
  target_link_libraries(oa-sim-sprite-animation PUBLIC oa-options)
endif()

if(BUILD_TESTING)
  oa_add_module_test(sprite-animation tests/animation_test.cpp PRIVATE oa-sim-sprite-animation)
endif()
