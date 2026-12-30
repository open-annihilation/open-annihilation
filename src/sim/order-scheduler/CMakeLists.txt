# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The order scheduler both games call. The caller supplies the record and the
# numbers; this library chooses none.
add_library(oa-sim-order-scheduler INTERFACE)
add_library(oa::sim::order_scheduler ALIAS oa-sim-order-scheduler)
target_include_directories(oa-sim-order-scheduler INTERFACE include)
target_compile_features(oa-sim-order-scheduler INTERFACE cxx_std_20)
target_link_libraries(oa-sim-order-scheduler INTERFACE oa-options)
if(BUILD_TESTING)
  add_executable(oa-sim-order-scheduler-test tests/wide_record_test.cpp)
  target_link_libraries(oa-sim-order-scheduler-test PRIVATE oa-sim-order-scheduler oa-test-support)
  add_test(NAME order-scheduler-wide-record COMMAND oa-sim-order-scheduler-test)
endif()
