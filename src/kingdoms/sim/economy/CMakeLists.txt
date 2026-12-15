# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms economy. Each seat's mogrium pool.
add_library(oa-kingdoms-sim-economy src/sim-economy-01.cpp)
add_library(oa::kingdoms::sim::economy ALIAS oa-kingdoms-sim-economy)
target_include_directories(oa-kingdoms-sim-economy PUBLIC include)
target_link_libraries(oa-kingdoms-sim-economy
  PUBLIC
    oa::kingdoms::core::game
    oa::kingdoms::sim::ai
    oa::kingdoms::sim::orders
  PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-economy PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-economy-test tests/sim-economy-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-economy-test
    PRIVATE oa-kingdoms-sim-economy oa-test-support oa-options)
  add_test(NAME kingdoms-sim-economy COMMAND oa-kingdoms-sim-economy-test)
endif()
