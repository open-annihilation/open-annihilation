# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Orders given to Kingdoms units. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-orders src/orders.cpp)
add_library(oa::kingdoms::sim::orders ALIAS oa-kingdoms-sim-orders)
target_include_directories(oa-kingdoms-sim-orders PUBLIC include)
target_link_libraries(oa-kingdoms-sim-orders PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-orders PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-orders-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-orders-test PRIVATE oa-kingdoms-sim-orders oa-test-support oa-options)
  add_test(NAME kingdoms-sim-orders COMMAND oa-kingdoms-sim-orders-test)
endif()
