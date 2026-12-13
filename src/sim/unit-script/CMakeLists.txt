# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Unit-script calls over a caller-supplied record and name table.
add_library(oa-sim-unit-script INTERFACE)
add_library(oa::sim::unit_script ALIAS oa-sim-unit-script)
target_include_directories(oa-sim-unit-script INTERFACE include)
target_compile_features(oa-sim-unit-script INTERFACE cxx_std_20)
target_link_libraries(oa-sim-unit-script INTERFACE oa-base-bytes oa-options)
if(BUILD_TESTING)
  # A record whose names, flag values and carry links differ from either game.
  add_executable(oa-unit-script-record-shape-test tests/record_shape_test.cpp)
  target_link_libraries(oa-unit-script-record-shape-test PRIVATE oa-sim-unit-script oa-test-support
    oa-options)
  add_test(NAME unit-script-record-shape COMMAND oa-unit-script-record-shape-test)

  # The same calls over the Kingdoms unit record.
  add_executable(oa-unit-script-kingdoms-record-test tests/kingdoms_record_test.cpp)
  target_link_libraries(oa-unit-script-kingdoms-record-test PRIVATE oa-sim-unit-script
    oa-kingdoms-core-unit oa-test-support oa-options)
  add_test(NAME unit-script-kingdoms-record COMMAND oa-unit-script-kingdoms-record-test)
endif()
