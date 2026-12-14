# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms computer players, their profile scripts and per-seat squad records.
add_library(oa-kingdoms-sim-ai
  src/sim-ai-01.cpp
  src/sim-ai-02.cpp
  src/sim-ai-04.cpp)
add_library(oa::kingdoms::sim::ai ALIAS oa-kingdoms-sim-ai)
target_include_directories(oa-kingdoms-sim-ai PUBLIC include)
target_link_libraries(oa-kingdoms-sim-ai
  PUBLIC oa-kingdoms-core-game oa::kingdoms::sim::orders oa::kingdoms::sim::movement
  PRIVATE oa-sim-ai-shared oa-options)
target_compile_features(oa-kingdoms-sim-ai PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-ai-test
    tests/sim-ai-01_test.cpp
    tests/sim-ai-02_test.cpp
    tests/sim-ai-04_test.cpp)
  target_link_libraries(oa-kingdoms-sim-ai-test
    PRIVATE
      oa-kingdoms-sim-ai
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-ai COMMAND oa-kingdoms-sim-ai-test)
endif()
