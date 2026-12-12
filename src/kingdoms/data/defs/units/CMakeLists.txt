# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit definitions. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-defs-units src/units.cpp)
add_library(oa::kingdoms::data::defs_units ALIAS oa-kingdoms-data-defs-units)
target_include_directories(oa-kingdoms-data-defs-units PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-units PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-units PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-units-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-units-test PRIVATE oa-kingdoms-data-defs-units oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-units COMMAND oa-kingdoms-data-defs-units-test)
endif()
