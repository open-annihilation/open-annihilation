# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-sim-unit-tests-shared src/arguments.cpp)
add_library(oa::sim::unit_tests_shared ALIAS oa-sim-unit-tests-shared)
target_include_directories(oa-sim-unit-tests-shared PUBLIC include)
target_compile_features(oa-sim-unit-tests-shared PUBLIC cxx_std_20)
target_link_libraries(oa-sim-unit-tests-shared PUBLIC oa-formats-tdf PRIVATE oa-options)

if(BUILD_TESTING)
  add_executable(oa-sim-unit-rules-test tests/unit_rules_test.cpp)
  target_link_libraries(oa-sim-unit-rules-test PRIVATE oa-sim-unit-tests-shared oa-test-support oa-options)
  add_test(NAME sim-unit-rules COMMAND oa-sim-unit-rules-test)
endif()
