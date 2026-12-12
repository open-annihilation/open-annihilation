# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms terrain kept ready to draw. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-terrain-cache src/terrain_cache.cpp)
add_library(oa::kingdoms::present::terrain_cache ALIAS oa-kingdoms-present-terrain-cache)
target_include_directories(oa-kingdoms-present-terrain-cache PUBLIC include)
target_link_libraries(oa-kingdoms-present-terrain-cache PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-terrain-cache PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-terrain-cache-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-terrain-cache-test PRIVATE oa-kingdoms-present-terrain-cache oa-test-support oa-options)
  add_test(NAME kingdoms-present-terrain-cache COMMAND oa-kingdoms-present-terrain-cache-test)
endif()
