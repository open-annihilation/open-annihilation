# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms terrain kept ready to draw: graphic units decoded when the view asks.
add_library(oa-kingdoms-present-terrain-cache src/terrain_cache.cpp)
add_library(oa::kingdoms::present::terrain_cache ALIAS oa-kingdoms-present-terrain-cache)
target_include_directories(oa-kingdoms-present-terrain-cache PUBLIC include)
target_link_libraries(oa-kingdoms-present-terrain-cache
  PUBLIC oa::kingdoms::core::game
  PRIVATE oa-kingdoms-present-core oa-kingdoms-present-output oa-formats-jpeg oa-options
    oa-platform-shims)
target_compile_features(oa-kingdoms-present-terrain-cache PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-terrain-cache-test tests/cache_test.cpp)
  target_link_libraries(oa-kingdoms-present-terrain-cache-test
    PRIVATE oa-kingdoms-present-terrain-cache oa-test-support oa-options oa-platform-shims)
  add_test(NAME kingdoms-present-terrain-cache COMMAND oa-kingdoms-present-terrain-cache-test)
  # The measurement lives outside this module. A module build file cannot name it with "..".
  add_subdirectory(${CMAKE_SOURCE_DIR}/tests/kingdoms/perf
    ${CMAKE_CURRENT_BINARY_DIR}/castle-perf)
endif()
