# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms sound definitions. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-defs-sounds src/sounds.cpp)
add_library(oa::kingdoms::data::defs_sounds ALIAS oa-kingdoms-data-defs-sounds)
target_include_directories(oa-kingdoms-data-defs-sounds PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-sounds PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-sounds PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-sounds-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-sounds-test PRIVATE oa-kingdoms-data-defs-sounds oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-sounds COMMAND oa-kingdoms-data-defs-sounds-test)
endif()
