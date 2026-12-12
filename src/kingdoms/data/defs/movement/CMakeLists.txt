# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movement-class definitions. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-defs-movement src/movement.cpp)
add_library(oa::kingdoms::data::defs_movement ALIAS oa-kingdoms-data-defs-movement)
target_include_directories(oa-kingdoms-data-defs-movement PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-movement PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-movement PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-movement-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-movement-test PRIVATE oa-kingdoms-data-defs-movement oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-movement COMMAND oa-kingdoms-data-defs-movement-test)
endif()
