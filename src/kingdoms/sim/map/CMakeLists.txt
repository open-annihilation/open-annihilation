# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms map routines: picture rows, plot features, path costs and footprints.
oa_add_module_library(oa-kingdoms-sim-map src/cells.cpp src/minimap.cpp src/paths.cpp
  src/areas.cpp src/footprint.cpp src/terrain.cpp src/search.cpp
  PUBLIC
    oa::sim::ai_shared
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::data::defs_movement
    oa::kingdoms::sim::visibility
    oa::kingdoms::core::combat
    oa::data::save_bank
    oa::kingdoms::sim::core_effect
  PRIVATE
    oa-options
    oa::base::game_math
    oa::sim::build_site
    oa::sim::occupancy_shared
    oa::kingdoms::sim::movement)
# Carry links pull in movement after the first map scan. On the second
# scan terrain pulls in visibility, which needs the map's sight disk and
# minimap. Give static linkers a third scan of this dependency cycle.
set_property(TARGET oa-kingdoms-sim-map PROPERTY LINK_INTERFACE_MULTIPLICITY 3)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-map-cells tests/cells_test.cpp
    PRIVATE oa-kingdoms-sim-map oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-map-minimap tests/minimap_test.cpp
    PRIVATE oa-kingdoms-sim-map oa::kingdoms::sim::core oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-map-paths tests/paths_test.cpp
    PRIVATE oa-kingdoms-sim-map oa::kingdoms::audio::sound oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-map-areas tests/areas_test.cpp
    PRIVATE oa-kingdoms-sim-map oa::kingdoms::sim::core_effect oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-map-footprint tests/footprint_test.cpp
    PRIVATE oa-kingdoms-sim-map oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-map-terrain tests/terrain_test.cpp
    PRIVATE oa-kingdoms-sim-map oa::kingdoms::sim::movement oa-test-support oa-options
      oa-sim-feature-runtime oa-sim-unit-movement)
  oa_add_module_test(kingdoms-sim-map-search tests/search_test.cpp
    PRIVATE oa-kingdoms-sim-map oa-test-support oa-options)
endif()
