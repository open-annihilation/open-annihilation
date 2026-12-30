# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Time and memory to read one heavy window of castle.tnt's ground.
if(BUILD_TESTING)
  add_executable(oa-kingdoms-terrain-cache-castle castle_cache.cpp)
  target_link_libraries(oa-kingdoms-terrain-cache-castle
    PRIVATE oa-kingdoms-present-terrain-cache oa-kingdoms-present-terrain
      oa-present-gpu-world oa-formats-tnt oa-formats-hpi
      oa-test-game-data oa-test-support oa-options)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64"
      AND NOT OA_SANITIZERS)
    target_compile_definitions(oa-kingdoms-terrain-cache-castle
      PRIVATE $<$<CONFIG:Check>:OA_CASTLE_LINUX_CHECK>)
  endif()
  target_link_libraries(oa-kingdoms-terrain-cache-castle PRIVATE oa-platform-shims)
  if(COMMAND oa_kingdoms_game_data_tests)
    add_test(NAME kingdoms-terrain-cache-castle-data
      COMMAND oa-kingdoms-terrain-cache-castle)
    oa_kingdoms_game_data_tests(kingdoms-terrain-cache-castle-data)
    set_tests_properties(kingdoms-terrain-cache-castle-data PROPERTIES TIMEOUT 300)
  endif()
endif()
