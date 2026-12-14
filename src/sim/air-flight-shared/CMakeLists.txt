# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-air-flight-shared INTERFACE)
add_library(oa::sim::air_flight_shared ALIAS oa-sim-air-flight-shared)
target_include_directories(oa-sim-air-flight-shared INTERFACE include)
target_compile_features(oa-sim-air-flight-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-air-flight-shared INTERFACE oa::base::game_math oa-options)

if(BUILD_TESTING)
  add_executable(oa-sim-air-flight-shared-test tests/shape_test.cpp)
  target_link_libraries(oa-sim-air-flight-shared-test PRIVATE oa-sim-air-flight-shared oa-test-support)
  add_test(NAME sim-air-flight-shared-shape COMMAND oa-sim-air-flight-shared-test)
endif()
