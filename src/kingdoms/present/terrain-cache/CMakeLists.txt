# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms' ground sections kept ready to draw, within the machine's terrain budget.
oa_add_module_library(oa-kingdoms-present-terrain-cache src/terrain_cache.cpp
  PUBLIC oa::kingdoms::core::game
  PRIVATE oa-present-gpu-world oa-options oa-platform-shims)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-terrain-cache tests/cache_test.cpp
    PRIVATE oa-kingdoms-present-terrain-cache oa-present-gpu-world oa-test-support oa-options
      oa-platform-shims)
  # The measurement lives outside this module. A module build file cannot name it with "..".
  add_subdirectory(${CMAKE_SOURCE_DIR}/tests/kingdoms/perf
    ${CMAKE_CURRENT_BINARY_DIR}/castle-perf)
endif()
