# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# How Kingdoms units move. Flying footprints and path grids are declared here.
add_library(oa-kingdoms-sim-movement src/flyers.cpp src/sim-move-13.cpp)
add_library(oa::kingdoms::sim::movement ALIAS oa-kingdoms-sim-movement)
target_include_directories(oa-kingdoms-sim-movement PUBLIC include)
target_link_libraries(oa-kingdoms-sim-movement
  PUBLIC
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::data::defs_movement
  PRIVATE
    oa-options)
target_compile_features(oa-kingdoms-sim-movement PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-movement-test tests/flyers_test.cpp)
  target_link_libraries(oa-kingdoms-sim-movement-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-movement COMMAND oa-kingdoms-sim-movement-test)

  add_executable(oa-kingdoms-sim-path-grids-test tests/sim-move-13_test.cpp)
  target_link_libraries(oa-kingdoms-sim-path-grids-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-path-grids COMMAND oa-kingdoms-sim-path-grids-test)
endif()
