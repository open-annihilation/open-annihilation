# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-unit-slots-shared INTERFACE)
add_library(oa::sim::unit_slots_shared ALIAS oa-sim-unit-slots-shared)
target_include_directories(oa-sim-unit-slots-shared INTERFACE include)
target_compile_features(oa-sim-unit-slots-shared INTERFACE cxx_std_20)
target_link_libraries(oa-sim-unit-slots-shared INTERFACE oa-options)

if(BUILD_TESTING)
  add_executable(oa-sim-unit-slots-shared-test tests/shape_test.cpp)
  target_link_libraries(oa-sim-unit-slots-shared-test PRIVATE oa-sim-unit-slots-shared oa-test-support)
  add_test(NAME sim-unit-slots-shared COMMAND oa-sim-unit-slots-shared-test)
endif()
