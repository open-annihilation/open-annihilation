# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms unit record shared by the simulation. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-core-unit src/unit.cpp)
add_library(oa::kingdoms::core::unit ALIAS oa-kingdoms-core-unit)
target_include_directories(oa-kingdoms-core-unit PUBLIC include)
target_link_libraries(oa-kingdoms-core-unit PRIVATE oa-options)
target_compile_features(oa-kingdoms-core-unit PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-core-unit-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-core-unit-test PRIVATE oa-kingdoms-core-unit oa-test-support oa-options)
  add_test(NAME kingdoms-core-unit COMMAND oa-kingdoms-core-unit-test)
endif()
