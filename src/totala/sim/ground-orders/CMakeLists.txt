# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_sim_ground_orders LANGUAGES CXX)
include(CTest)
oa_add_module_library(oa-sim-ground-orders src/orders.cpp src/goals.cpp src/navigator.cpp
  src/runtime.cpp src/movement_map.cpp src/search_trace.cpp src/search_heap.cpp
  src/search_worker.cpp src/shared_routes.cpp
  src/crowd_routes.cpp src/straight_route.cpp src/group_searches.cpp
  PUBLIC oa-data-match-rules oa-sim-simulation-state oa-sim-unit-spawn oa-sim-spatial-state
    oa-data-unit-definitions oa-base-game-math oa-sim-unit-movement oa-sim-ai-shared
  PRIVATE oa-base-bytes oa::sim::movement_grid oa::sim::air_flight_shared)
if(TARGET oa-options)
  target_link_libraries(oa-sim-ground-orders PUBLIC oa-options)
endif()
if(BUILD_TESTING)
  oa_add_module_test(ground-orders tests/orders_test.cpp PRIVATE oa-sim-ground-orders)
  oa_add_module_test(search-heap tests/search_heap_test.cpp
    PRIVATE oa-sim-ground-orders oa-test-support)
  oa_add_module_test(search-deferred-root tests/deferred_root_test.cpp
    PRIVATE oa-sim-ground-orders oa-test-support)
  oa_add_module_test(search-worker tests/search_worker_test.cpp
    PRIVATE oa-sim-ground-orders oa-data-limits)
  oa_add_module_test(search-groups tests/group_searches_test.cpp PRIVATE oa-sim-ground-orders)
  oa_add_module_test(shared-routes tests/shared_routes_test.cpp PRIVATE oa-sim-ground-orders)
  oa_add_module_test(movement-map tests/movement_map_test.cpp PRIVATE oa-sim-ground-orders
    oa-sim-movement-grid)
endif()
