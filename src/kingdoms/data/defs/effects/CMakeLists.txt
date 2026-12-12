# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms effect definitions. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-defs-effects src/effects.cpp)
add_library(oa::kingdoms::data::defs_effects ALIAS oa-kingdoms-data-defs-effects)
target_include_directories(oa-kingdoms-data-defs-effects PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-effects PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-effects PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-effects-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-effects-test PRIVATE oa-kingdoms-data-defs-effects oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-effects COMMAND oa-kingdoms-data-defs-effects-test)
endif()
