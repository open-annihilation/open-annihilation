# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms map routines: picture rows, plot features, path costs and footprints.
add_library(oa-kingdoms-sim-map src/sim-map-01.cpp src/sim-map-13.cpp src/sim-map-03.cpp src/sim-map-11.cpp src/sim-map-04.cpp src/sim-map-09.cpp src/sim-map-10.cpp src/sim-map-02.cpp)
add_library(oa::kingdoms::sim::map ALIAS oa-kingdoms-sim-map)
target_include_directories(oa-kingdoms-sim-map PUBLIC include)
target_link_libraries(oa-kingdoms-sim-map
  PUBLIC
    oa::sim::ai_shared
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::data::defs_movement
    oa::kingdoms::sim::visibility
    oa::kingdoms::core::combat
    oa::data::save_bank
  PRIVATE
    oa-options
    oa::base::game_math
    oa::sim::build_site
    oa::sim::occupancy_shared
    oa::kingdoms::sim::movement
  PUBLIC
    oa::kingdoms::sim::core_effect)
# Carry links pull in movement after the first map scan. On the second
# scan terrain pulls in visibility, which needs the map's sight disk and
# minimap. Give static linkers a third scan of this dependency cycle.
set_property(TARGET oa-kingdoms-sim-map PROPERTY LINK_INTERFACE_MULTIPLICITY 3)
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

  add_executable(oa-kingdoms-sim-map-minimap-test tests/sim-map-03_test.cpp)
  target_link_libraries(oa-kingdoms-sim-map-minimap-test
    PRIVATE oa-kingdoms-sim-map oa::kingdoms::sim::core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-map-minimap COMMAND oa-kingdoms-sim-map-minimap-test)

  add_executable(oa-kingdoms-sim-map-paths-test tests/sim-map-11_test.cpp)
  target_link_libraries(oa-kingdoms-sim-map-paths-test
    PRIVATE oa-kingdoms-sim-map oa::kingdoms::audio::sound oa-test-support oa-options)
  add_test(NAME kingdoms-sim-map-paths COMMAND oa-kingdoms-sim-map-paths-test)

  add_executable(oa-kingdoms-sim-map-areas-test tests/sim-map-04_test.cpp)
  target_link_libraries(oa-kingdoms-sim-map-areas-test
    PRIVATE oa-kingdoms-sim-map oa::kingdoms::sim::core_effect oa-test-support oa-options)
  add_test(NAME kingdoms-sim-map-areas COMMAND oa-kingdoms-sim-map-areas-test)

  add_executable(oa-kingdoms-sim-map-footprint-test tests/sim-map-09_test.cpp)
  target_link_libraries(oa-kingdoms-sim-map-footprint-test
    PRIVATE oa-kingdoms-sim-map oa-test-support oa-options)
  add_test(NAME kingdoms-sim-map-footprint COMMAND oa-kingdoms-sim-map-footprint-test)

  add_executable(oa-kingdoms-sim-map-terrain-test tests/sim-map-10_test.cpp)
  target_link_libraries(oa-kingdoms-sim-map-terrain-test
    PRIVATE oa-kingdoms-sim-map oa::kingdoms::sim::movement oa-test-support oa-options
            oa-sim-feature-runtime oa-sim-unit-movement)
  add_test(NAME kingdoms-sim-map-terrain COMMAND oa-kingdoms-sim-map-terrain-test)

  add_executable(oa-kingdoms-sim-map-search-test tests/sim-map-02_test.cpp)
  target_link_libraries(oa-kingdoms-sim-map-search-test
    PRIVATE oa-kingdoms-sim-map oa-test-support oa-options)
  add_test(NAME kingdoms-sim-map-search COMMAND oa-kingdoms-sim-map-search-test)
endif()
