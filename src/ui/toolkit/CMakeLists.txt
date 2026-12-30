# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The window, control, scroll and edit bodies over a caller's own records, and
# the resource services they draw and sound through.
oa_add_module_library(oa-ui-toolkit src/services.cpp
  PUBLIC oa-base-game-math oa-present-surface
  PRIVATE oa-options)

if(BUILD_TESTING)
  # The bodies over made-up record shapes.
  add_executable(oa-ui-toolkit-records-shape-test tests/records_shape_test.cpp)
  target_link_libraries(oa-ui-toolkit-records-shape-test PRIVATE oa-ui-toolkit)
  add_test(NAME boneyards-records-shape COMMAND oa-ui-toolkit-records-shape-test)
  add_executable(oa-ui-toolkit-routing-shape-test tests/routing_shape_test.cpp)
  target_link_libraries(oa-ui-toolkit-routing-shape-test PRIVATE oa-ui-toolkit)
  add_test(NAME boneyards-routing-shape COMMAND oa-ui-toolkit-routing-shape-test)

  # The bodies over packed Kingdoms records. Only the first depends on the
  # game's widgets, for their access to those records.
  add_executable(oa-ui-toolkit-kingdoms-records-test tests/kingdoms_records_test.cpp)
  target_link_libraries(oa-ui-toolkit-kingdoms-records-test
    PRIVATE oa-ui-toolkit oa-kingdoms-core-ui oa-kingdoms-ui-gui oa-test-support)
  add_test(NAME boneyards-kingdoms-records COMMAND oa-ui-toolkit-kingdoms-records-test)
  add_executable(oa-ui-toolkit-kingdoms-routing-test tests/kingdoms_routing_test.cpp)
  target_link_libraries(oa-ui-toolkit-kingdoms-routing-test
    PRIVATE oa-ui-toolkit oa-kingdoms-core-ui oa-test-support)
  add_test(NAME boneyards-kingdoms-routing COMMAND oa-ui-toolkit-kingdoms-routing-test)

  set_tests_properties(boneyards-records-shape boneyards-routing-shape boneyards-kingdoms-records
    boneyards-kingdoms-routing PROPERTIES TIMEOUT 120)
endif()
