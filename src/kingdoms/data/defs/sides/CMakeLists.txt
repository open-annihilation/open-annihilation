# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms side definitions. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-defs-sides src/sides.cpp)
add_library(oa::kingdoms::data::defs_sides ALIAS oa-kingdoms-data-defs-sides)
target_include_directories(oa-kingdoms-data-defs-sides PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-sides PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-sides PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-sides-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-sides-test PRIVATE oa-kingdoms-data-defs-sides oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-sides COMMAND oa-kingdoms-data-defs-sides-test)
endif()
