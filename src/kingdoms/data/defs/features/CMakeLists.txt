# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms map-feature definitions. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-data-defs-features src/features.cpp)
add_library(oa::kingdoms::data::defs_features ALIAS oa-kingdoms-data-defs-features)
target_include_directories(oa-kingdoms-data-defs-features PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-features PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-defs-features PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-features-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-features-test PRIVATE oa-kingdoms-data-defs-features oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-features COMMAND oa-kingdoms-data-defs-features-test)
endif()
