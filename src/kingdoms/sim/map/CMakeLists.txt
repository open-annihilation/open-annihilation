# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms map routines: picture rows, plot features, path costs and footprints.
add_library(oa-kingdoms-sim-map src/sim-map-01.cpp src/sim-map-13.cpp)
add_library(oa::kingdoms::sim::map ALIAS oa-kingdoms-sim-map)
target_include_directories(oa-kingdoms-sim-map PUBLIC include)
target_link_libraries(oa-kingdoms-sim-map
  PUBLIC
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::data::defs_movement
  PRIVATE
    oa-options)
target_compile_features(oa-kingdoms-sim-map PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-map-test tests/sim-map-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-map-test
    PRIVATE oa-kingdoms-sim-map oa-test-support oa-options)
  add_test(NAME kingdoms-sim-map COMMAND oa-kingdoms-sim-map-test)

  add_executable(oa-kingdoms-sim-map-cells-test tests/sim-map-13_test.cpp)
  target_link_libraries(oa-kingdoms-sim-map-cells-test
    PRIVATE oa-kingdoms-sim-map oa-test-support oa-options)
  add_test(NAME kingdoms-sim-map-cells COMMAND oa-kingdoms-sim-map-cells-test)
endif()
