# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Orders given to Kingdoms units: one source for each unit, and the names of
# the routines those units have not implemented.
oa_add_module_library(oa-kingdoms-sim-orders
  src/ground_orders.cpp
  src/chase_orders.cpp
  src/reclaim_orders.cpp
  src/builder_squads.cpp
  src/builder_tick.cpp
  src/build_sites.cpp
  src/build_queue.cpp
  src/nearby_units.cpp
  src/vtol_formation.cpp
  src/vtol_flight.cpp
  src/landing_orders.cpp
  src/air_patrol.cpp
  src/air_strike.cpp
  src/vtol_build.cpp
  src/order_queue.cpp
  src/order_store.cpp
  src/order_commands.cpp
  src/order_choice.cpp
  src/flying_goal.cpp
  src/placement.cpp
  src/squad_slots.cpp
  src/order_text.cpp
  src/formation_span.cpp
  src/seat_selection.cpp
  src/issue_orders.cpp
  src/order_reach.cpp
  src/construction_orders.cpp
  src/seat_orders.cpp
  src/site_kickout.cpp
  src/order_pieces.cpp
  src/seat_grids.cpp
  src/command_dispatch.cpp
  PUBLIC
    oa::data::match_rules
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::kingdoms::sim::core_effect
    oa::data::match_rules oa-sim-factory-controls oa-sim-site-clearing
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
    oa::kingdoms::sim::visibility
    oa::kingdoms::sim::ai
    oa::sim::ai_shared
    oa::sim::air_goal_shared
    oa::sim::build_site
    oa::sim::order_scheduler
    oa::sim::selection_shared
    oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-orders-flying-goal tests/flying_goal_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::kingdoms::sim::movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-unit-callback tests/unit_callback_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders tests/layout_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-ground-orders tests/ground_orders_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-site-kickout tests/site_kickout_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-chase-orders tests/chase_orders_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::kingdoms::sim::combat oa::base::game_math oa-test-support
      oa-options)
  oa_add_module_test(kingdoms-sim-orders-reclaim-orders tests/reclaim_orders_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-builder-squads tests/builder_squads_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-builder-tick tests/builder_tick_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-build-sites tests/build_sites_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-platform-shims oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-build-queue tests/build_queue_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-nearby-units tests/nearby_units_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-vtol-formation tests/vtol_formation_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-vtol-flight tests/vtol_flight_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-landing-orders tests/landing_orders_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-air-patrol tests/air_patrol_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-air-strike tests/air_strike_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  # Observe direct calls in this test alone, including destruction of an empty order.
  oa_add_module_test(kingdoms-sim-orders-vtol-build tests/vtol_build_test.cpp
    src/vtol_build.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  target_compile_definitions(oa-kingdoms-sim-orders-vtol-build-test PRIVATE
    order_destroy=checked_destroy
    order_queue_at_head=checked_queue
    net_send_unit_activity=checked_activity
    sim_choose_order_script=checked_choice
    random_bounded=checked_draw)
  oa_add_module_test(kingdoms-sim-orders-order-queue tests/order_queue_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::bytes oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-order-commands tests/order_commands_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-order-choice tests/order_choice_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-placement tests/placement_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::kingdoms::sim::movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-squad-slots tests/squad_slots_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-order-text tests/order_text_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-formation-span tests/formation_span_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-issue-orders tests/issue_orders_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-order-reach tests/order_reach_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-construction-orders tests/construction_orders_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  target_compile_features(oa-kingdoms-sim-orders-construction-orders-test PRIVATE cxx_std_20)
  oa_add_module_test(kingdoms-sim-orders-seat-and-vtol tests/seat_orders_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-order-pieces tests/order_pieces_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::base::game_math oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-seat-grids tests/seat_grids_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::kingdoms::data::defs_movement oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-orders-command-dispatch tests/command_dispatch_test.cpp
    PRIVATE oa-kingdoms-sim-orders oa::kingdoms::sim::core oa-test-support oa-options)
endif()
