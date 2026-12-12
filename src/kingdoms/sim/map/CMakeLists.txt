# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms maps in the battle. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-map src/map.cpp)
add_library(oa::kingdoms::sim::map ALIAS oa-kingdoms-sim-map)
target_include_directories(oa-kingdoms-sim-map PUBLIC include)
target_link_libraries(oa-kingdoms-sim-map PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-map PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-map-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-map-test PRIVATE oa-kingdoms-sim-map oa-test-support oa-options)
  add_test(NAME kingdoms-sim-map COMMAND oa-kingdoms-sim-map-test)
endif()
