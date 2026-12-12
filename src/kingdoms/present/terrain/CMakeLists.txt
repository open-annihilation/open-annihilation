# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms terrain. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-terrain src/terrain.cpp)
add_library(oa::kingdoms::present::terrain ALIAS oa-kingdoms-present-terrain)
target_include_directories(oa-kingdoms-present-terrain PUBLIC include)
target_link_libraries(oa-kingdoms-present-terrain PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-terrain PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-terrain-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-terrain-test PRIVATE oa-kingdoms-present-terrain oa-test-support oa-options)
  add_test(NAME kingdoms-present-terrain COMMAND oa-kingdoms-present-terrain-test)
endif()
