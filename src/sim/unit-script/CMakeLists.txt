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
  oa_add_module_test(unit-script-record-shape tests/record_shape_test.cpp
    PRIVATE oa-sim-unit-script oa-test-support oa-options)

  # The same calls over the Kingdoms unit record.
  oa_add_module_test(unit-script-kingdoms-record tests/kingdoms_record_test.cpp
    PRIVATE oa-sim-unit-script oa-kingdoms-core-unit oa-test-support oa-options)
endif()
