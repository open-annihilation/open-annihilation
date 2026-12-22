# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# How Kingdoms units move. Flying footprints and path grids are declared here.
add_library(oa-kingdoms-sim-movement src/flyers.cpp src/carry_links.cpp src/sim-move-13.cpp src/sim-move-08.cpp
                       src/sim-move-07.cpp src/sim-move-10.cpp src/sim-move-06.cpp src/sim-move-04.cpp
                       src/sim-move-03.cpp src/sim-move-05.cpp src/sim-move-02.cpp)
add_library(oa::kingdoms::sim::movement ALIAS oa-kingdoms-sim-movement)
target_include_directories(oa-kingdoms-sim-movement PUBLIC include)
target_link_libraries(oa-kingdoms-sim-movement
  PUBLIC
    oa::kingdoms::core::unit
    oa::kingdoms::core::net
    oa::kingdoms::core::game
    oa::kingdoms::core::combat
    oa::kingdoms::data::defs_movement
    oa::kingdoms::sim::map
    oa::data::save_bank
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
target_compile_features(oa-kingdoms-sim-movement PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-carry-links-test tests/carry_links_test.cpp)
  target_link_libraries(oa-kingdoms-sim-carry-links-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-carry-links COMMAND oa-kingdoms-sim-carry-links-test)

  add_executable(oa-kingdoms-sim-movement-test tests/flyers_test.cpp)
  target_link_libraries(oa-kingdoms-sim-movement-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-movement COMMAND oa-kingdoms-sim-movement-test)

  add_executable(oa-kingdoms-sim-path-grids-test tests/sim-move-13_test.cpp)
  target_link_libraries(oa-kingdoms-sim-path-grids-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-path-grids COMMAND oa-kingdoms-sim-path-grids-test)

  add_executable(oa-kingdoms-sim-vtol-goal-test tests/sim-move-08_test.cpp)
  target_link_libraries(oa-kingdoms-sim-vtol-goal-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-vtol-goal COMMAND oa-kingdoms-sim-vtol-goal-test)

  add_executable(oa-kingdoms-sim-steps-test tests/sim-move-07_test.cpp)
  target_link_libraries(oa-kingdoms-sim-steps-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-steps COMMAND oa-kingdoms-sim-steps-test)


  add_executable(oa-kingdoms-sim-path-nav-test tests/sim-move-10_test.cpp)
  target_link_libraries(oa-kingdoms-sim-path-nav-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-path-nav COMMAND oa-kingdoms-sim-path-nav-test)

  add_executable(oa-kingdoms-sim-move-grade-test tests/sim-move-06_test.cpp)
  target_link_libraries(oa-kingdoms-sim-move-grade-test
    PRIVATE oa-kingdoms-sim-movement oa-sim-occupancy-shared-test-cases oa-test-support oa-options)
  add_test(NAME kingdoms-sim-move-grade COMMAND oa-kingdoms-sim-move-grade-test)

  add_executable(oa-kingdoms-sim-move-03-test tests/sim-move-03_test.cpp)
  target_link_libraries(oa-kingdoms-sim-move-03-test
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  add_test(NAME kingdoms-sim-move-03 COMMAND oa-kingdoms-sim-move-03-test)

  add_executable(oa-kingdoms-sim-movement-flight-test tests/flight_test.cpp)
  target_link_libraries(oa-kingdoms-sim-movement-flight-test
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  add_test(NAME kingdoms-sim-movement-flight COMMAND oa-kingdoms-sim-movement-flight-test)

  add_executable(oa-kingdoms-sim-class-motion-test tests/sim-move-04_test.cpp)
  target_link_libraries(oa-kingdoms-sim-class-motion-test
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  add_test(NAME kingdoms-sim-class-motion COMMAND oa-kingdoms-sim-class-motion-test)

  add_executable(oa-kingdoms-sim-class-passability-test tests/class_passability_test.cpp)
  target_link_libraries(oa-kingdoms-sim-class-passability-test
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  add_test(NAME kingdoms-sim-class-passability COMMAND oa-kingdoms-sim-class-passability-test)

  add_executable(oa-kingdoms-sim-class-grid-test tests/class_grid_test.cpp)
  target_link_libraries(oa-kingdoms-sim-class-grid-test
    PRIVATE oa-kingdoms-sim-movement oa::kingdoms::sim::script oa-test-support oa-options)
  add_test(NAME kingdoms-sim-class-grid COMMAND oa-kingdoms-sim-class-grid-test)

  add_executable(oa-kingdoms-sim-nav-goals-test tests/sim-move-05_test.cpp)
  target_link_libraries(oa-kingdoms-sim-nav-goals-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-nav-goals COMMAND oa-kingdoms-sim-nav-goals-test)


  add_executable(oa-kingdoms-sim-path-search-test tests/sim-move-02_test.cpp)
  target_link_libraries(oa-kingdoms-sim-path-search-test
    PRIVATE oa-kingdoms-sim-movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-path-search COMMAND oa-kingdoms-sim-path-search-test)

endif()
