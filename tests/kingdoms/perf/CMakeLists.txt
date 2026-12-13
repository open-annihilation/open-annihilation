# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Decode time and cache memory for one heavy window of castle.tnt.
if(BUILD_TESTING)
  add_executable(oa-kingdoms-terrain-cache-castle castle_cache.cpp)
  target_link_libraries(oa-kingdoms-terrain-cache-castle
    PRIVATE oa-kingdoms-present-terrain-cache oa-formats-tnt oa-formats-hpi
      oa-test-game-data oa-test-support oa-options)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64"
      AND NOT OA_SANITIZERS)
    target_compile_definitions(oa-kingdoms-terrain-cache-castle
      PRIVATE $<$<CONFIG:Check>:OA_CASTLE_LINUX_CHECK>)
  endif()
  if(WIN32)
    target_link_libraries(oa-kingdoms-terrain-cache-castle PRIVATE oa-platform-shims)
  endif()
  if(COMMAND oa_kingdoms_game_data_tests)
    # Separate processes give each cache size its own peak resident set.
    add_test(NAME kingdoms-terrain-cache-castle-data
      COMMAND oa-kingdoms-terrain-cache-castle)
    add_test(NAME kingdoms-terrain-cache-castle-large-data
      COMMAND oa-kingdoms-terrain-cache-castle --large)
    oa_kingdoms_game_data_tests(kingdoms-terrain-cache-castle-data
      kingdoms-terrain-cache-castle-large-data)
    set_tests_properties(kingdoms-terrain-cache-castle-data
      kingdoms-terrain-cache-castle-large-data PROPERTIES TIMEOUT 300)
  endif()
endif()
