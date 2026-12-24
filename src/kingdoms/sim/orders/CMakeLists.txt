# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Orders given to Kingdoms units: one source for each unit, and the names of
# the routines those units have not implemented.
add_library(oa-kingdoms-sim-orders
  src/sim-orders-01.cpp
  src/sim-orders-02.cpp
  src/sim-orders-03.cpp
  src/sim-orders-04.cpp
  src/sim-orders-05.cpp
  src/sim-orders-06.cpp
  src/sim-orders-07.cpp
  src/sim-orders-08.cpp
  src/sim-orders-09.cpp
  src/sim-orders-10.cpp
  src/sim-orders-11.cpp
  src/sim-orders-12.cpp
  src/sim-orders-13.cpp
  src/sim-orders-14.cpp
  src/sim-orders-15.cpp
  src/order_store.cpp
  src/sim-orders-16.cpp
  src/sim-orders-17.cpp
  src/flying_goal.cpp
  src/sim-orders-18.cpp
  src/sim-orders-19.cpp
  src/sim-orders-20.cpp
  src/sim-orders-21.cpp
  src/seat_selection.cpp
  src/sim-orders-22.cpp
  src/sim-orders-23.cpp
  src/sim-orders-24.cpp
  src/sim-orders-25.cpp
  src/sim-orders-26.cpp
  src/sim-orders-27.cpp
  src/sim-orders-28.cpp)
add_library(oa::kingdoms::sim::orders ALIAS oa-kingdoms-sim-orders)
target_include_directories(oa-kingdoms-sim-orders PUBLIC include)
target_link_libraries(oa-kingdoms-sim-orders
  PUBLIC
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::sim::core_effect
    oa::data::save_bank
    oa::kingdoms::core::combat
    oa::kingdoms::sim::map
    oa::kingdoms::sim::features
    oa::kingdoms::sim::movement
  PRIVATE
    oa::data::save_orders
    oa::formats::tdf
    oa::base::bytes
    oa::base::game_math
    oa::base::rand15
    oa::sim::unit_events
    oa::sim::unit_tests_shared
    oa::kingdoms::sim::movement
    oa::kingdoms::sim::visibility
    oa::kingdoms::sim::ai
    oa::sim::ai_shared
    oa::sim::air_goal_shared
    oa::sim::build_site
    oa::sim::order_scheduler
    oa::sim::selection_shared
    oa-options)
target_compile_features(oa-kingdoms-sim-orders PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-orders-flying-goal-test tests/flying_goal_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-flying-goal-test PRIVATE
    oa-kingdoms-sim-orders oa::kingdoms::sim::movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-flying-goal COMMAND oa-kingdoms-sim-orders-flying-goal-test)

  add_executable(oa-kingdoms-sim-orders-callback-test tests/unit_callback_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-callback-test PRIVATE
    oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-unit-callback COMMAND oa-kingdoms-sim-orders-callback-test)

  add_executable(oa-kingdoms-sim-orders-test tests/layout_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders COMMAND oa-kingdoms-sim-orders-test)

  add_executable(oa-kingdoms-sim-orders-01-test tests/sim-orders-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-01-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-ground-orders
    COMMAND oa-kingdoms-sim-orders-01-test)
  add_executable(oa-kingdoms-sim-orders-02-test tests/sim-orders-02_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-02-test
    PRIVATE oa-kingdoms-sim-orders oa::kingdoms::sim::combat oa::base::game_math oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-chase-orders
    COMMAND oa-kingdoms-sim-orders-02-test)
  add_executable(oa-kingdoms-sim-orders-03-test tests/sim-orders-03_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-03-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-reclaim-orders
    COMMAND oa-kingdoms-sim-orders-03-test)
  add_executable(oa-kingdoms-sim-orders-04-test tests/sim-orders-04_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-04-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-builder-squads
    COMMAND oa-kingdoms-sim-orders-04-test)
  add_executable(oa-kingdoms-sim-orders-05-test tests/sim-orders-05_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-05-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-builder-tick
    COMMAND oa-kingdoms-sim-orders-05-test)
  add_executable(oa-kingdoms-sim-orders-06-test tests/sim-orders-06_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-06-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-platform-shims oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-build-sites
    COMMAND oa-kingdoms-sim-orders-06-test)
  add_executable(oa-kingdoms-sim-orders-07-test tests/sim-orders-07_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-07-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-build-queue
    COMMAND oa-kingdoms-sim-orders-07-test)
  add_executable(oa-kingdoms-sim-orders-08-test tests/sim-orders-08_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-08-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-nearby-units
    COMMAND oa-kingdoms-sim-orders-08-test)
  add_executable(oa-kingdoms-sim-orders-09-test tests/sim-orders-09_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-09-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-vtol-formation
    COMMAND oa-kingdoms-sim-orders-09-test)
  add_executable(oa-kingdoms-sim-orders-10-test tests/sim-orders-10_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-10-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-vtol-flight
    COMMAND oa-kingdoms-sim-orders-10-test)
  add_executable(oa-kingdoms-sim-orders-11-test tests/sim-orders-11_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-11-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-landing-orders
    COMMAND oa-kingdoms-sim-orders-11-test)
  add_executable(oa-kingdoms-sim-orders-12-test tests/sim-orders-12_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-12-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-air-patrol
    COMMAND oa-kingdoms-sim-orders-12-test)
  add_executable(oa-kingdoms-sim-orders-13-test tests/sim-orders-13_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-13-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-air-strike
    COMMAND oa-kingdoms-sim-orders-13-test)
  # Observe direct calls in this test alone, including destruction of an empty order.
  add_executable(oa-kingdoms-sim-orders-14-test tests/sim-orders-14_test.cpp src/sim-orders-14.cpp)
  target_compile_definitions(oa-kingdoms-sim-orders-14-test PRIVATE
    order_destroy=checked_destroy
    order_queue_at_head=checked_queue
    net_send_unit_activity=checked_activity
    sim_choose_order_script=checked_choice
    random_bounded=checked_draw)
  target_link_libraries(oa-kingdoms-sim-orders-14-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-vtol-build
    COMMAND oa-kingdoms-sim-orders-14-test)
  add_executable(oa-kingdoms-sim-orders-15-test tests/sim-orders-15_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-15-test
    PRIVATE oa-kingdoms-sim-orders oa::base::bytes oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-order-queue
    COMMAND oa-kingdoms-sim-orders-15-test)
  add_executable(oa-kingdoms-sim-orders-16-test tests/sim-orders-16_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-16-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-order-commands
    COMMAND oa-kingdoms-sim-orders-16-test)
  add_executable(oa-kingdoms-sim-orders-17-test tests/sim-orders-17_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-17-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-order-choice
    COMMAND oa-kingdoms-sim-orders-17-test)
  add_executable(oa-kingdoms-sim-orders-18-test tests/sim-orders-18_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-18-test
    PRIVATE oa-kingdoms-sim-orders oa::kingdoms::sim::movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-placement
    COMMAND oa-kingdoms-sim-orders-18-test)
  add_executable(oa-kingdoms-sim-orders-19-test tests/sim-orders-19_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-19-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-squad-slots
    COMMAND oa-kingdoms-sim-orders-19-test)
  add_executable(oa-kingdoms-sim-orders-20-test tests/sim-orders-20_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-20-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-order-text
    COMMAND oa-kingdoms-sim-orders-20-test)
  add_executable(oa-kingdoms-sim-orders-21-test tests/sim-orders-21_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-21-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-formation-span
    COMMAND oa-kingdoms-sim-orders-21-test)
  add_executable(oa-kingdoms-sim-orders-22-test tests/sim-orders-22_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-22-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-issue-orders
    COMMAND oa-kingdoms-sim-orders-22-test)
  add_executable(oa-kingdoms-sim-orders-23-test tests/sim-orders-23_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-23-test
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-order-reach
    COMMAND oa-kingdoms-sim-orders-23-test)
  add_executable(oa-kingdoms-sim-orders-24-test tests/sim-orders-24_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-24-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  target_compile_features(oa-kingdoms-sim-orders-24-test PRIVATE cxx_std_20)
  add_test(NAME kingdoms-sim-orders-construction-orders
    COMMAND oa-kingdoms-sim-orders-24-test)
  add_executable(oa-kingdoms-sim-orders-25-test tests/sim-orders-25_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-25-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-seat-and-vtol
    COMMAND oa-kingdoms-sim-orders-25-test)
  add_executable(oa-kingdoms-sim-orders-26-test tests/sim-orders-26_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-26-test
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-order-pieces
    COMMAND oa-kingdoms-sim-orders-26-test)
  add_executable(oa-kingdoms-sim-orders-27-test tests/sim-orders-27_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-27-test
    PRIVATE oa-kingdoms-sim-orders oa::kingdoms::data::defs_movement oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-seat-grids
    COMMAND oa-kingdoms-sim-orders-27-test)
  add_executable(oa-kingdoms-sim-orders-28-test tests/sim-orders-28_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-28-test
    PRIVATE oa-kingdoms-sim-orders oa::kingdoms::sim::core oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders-command-dispatch
    COMMAND oa-kingdoms-sim-orders-28-test)
endif()
