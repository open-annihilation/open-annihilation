# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# How Kingdoms units move. Flying footprints and path grids are declared here.
oa_add_module_library(oa-kingdoms-sim-movement src/flyers.cpp src/carry_links.cpp
  src/path_grids.cpp src/vtol_goal.cpp src/track.cpp src/path_nav.cpp
  src/grades.cpp src/class_motion.cpp src/ground.cpp src/goals.cpp
  src/path_search.cpp
  PUBLIC
    oa::kingdoms::core::unit
    oa::kingdoms::core::net
    oa::kingdoms::core::game
    oa::kingdoms::core::combat
    oa::kingdoms::data::defs_movement
    oa::kingdoms::sim::map
    oa::data::save_bank
    oa::base::threads
  PRIVATE
    oa::base::bytes
    oa::sim::movement_grid
    oa::sim::occupancy_shared
    oa::sim::unit_events
    oa::sim::ai_shared
    oa::sim::air_flight_shared
    oa::base::game_math
    oa::kingdoms::sim::script
    oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-carry-links tests/carry_links_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-movement tests/flyers_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-path-grids tests/path_grids_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-vtol-goal tests/vtol_goal_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-steps tests/track_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-path-nav tests/path_nav_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-move-grade tests/grades_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa-sim-occupancy-shared-test-cases oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-move-03 tests/ground_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-movement-flight tests/flight_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-class-motion tests/class_motion_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-class-passability tests/class_passability_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-class-grid tests/class_grid_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-nav-goals tests/goals_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-path-search tests/path_search_test.cpp
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
endif()
