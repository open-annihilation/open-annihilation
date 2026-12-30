# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Meteor storms over a record the caller supplies.
cmake_minimum_required(VERSION 3.24)
project(oa_sim_meteor LANGUAGES CXX)
include(CTest)
add_library(oa-sim-meteor INTERFACE)
add_library(oa::sim::meteor ALIAS oa-sim-meteor)
target_include_directories(oa-sim-meteor INTERFACE include)
target_compile_features(oa-sim-meteor INTERFACE cxx_std_20)
target_link_libraries(oa-sim-meteor INTERFACE oa-base-game-math)
if(BUILD_TESTING)
 add_executable(oa-sim-meteor-shape tests/shape_test.cpp)
 target_link_libraries(oa-sim-meteor-shape PRIVATE oa-sim-meteor)
 add_test(NAME sim-meteor-shape COMMAND oa-sim-meteor-shape)
endif()
