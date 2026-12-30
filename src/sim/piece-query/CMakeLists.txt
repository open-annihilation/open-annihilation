# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A piece's position, facing and query result. The records are the caller's.
add_library(oa-sim-piece-query INTERFACE)
add_library(oa::sim::piece_query ALIAS oa-sim-piece-query)
target_include_directories(oa-sim-piece-query INTERFACE include)
target_compile_features(oa-sim-piece-query INTERFACE cxx_std_20)
target_link_libraries(oa-sim-piece-query INTERFACE oa-base-game-math oa-options)
if(BUILD_TESTING)
  add_executable(oa-sim-piece-query-test tests/piece_query_test.cpp)
  target_link_libraries(oa-sim-piece-query-test PRIVATE oa-sim-piece-query oa-test-support)
  add_test(NAME piece-query COMMAND oa-sim-piece-query-test)
endif()
