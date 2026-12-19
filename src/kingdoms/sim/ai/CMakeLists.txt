# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms computer players. Seat knowledge, squad records, orders and profile scripts.
add_library(oa-kingdoms-sim-ai
  src/sim-ai-01.cpp
  src/sim-ai-02.cpp
  src/sim-ai-04.cpp)
add_library(oa::kingdoms::sim::ai ALIAS oa-kingdoms-sim-ai)
target_include_directories(oa-kingdoms-sim-ai PUBLIC include)
target_link_libraries(oa-kingdoms-sim-ai
  PUBLIC
    oa::kingdoms::core::game
    oa::kingdoms::core::combat
    oa::kingdoms::core::ui
    oa::kingdoms::data::tdf
    oa::kingdoms::sim::core
    oa::kingdoms::sim::map
    oa::kingdoms::sim::movement
    oa::kingdoms::sim::orders
  PRIVATE
    oa::base::game_math
    oa-base-rand15
    oa::sim::ai_shared
    oa-options)
target_compile_features(oa-kingdoms-sim-ai PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-ai-test
    tests/sim-ai-01_test.cpp
    tests/sim-ai-02_test.cpp
    tests/sim-ai-04_test.cpp)
  target_link_libraries(oa-kingdoms-sim-ai-test
    PRIVATE
      oa-kingdoms-sim-ai
      oa::sim::ai_shared
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-ai COMMAND oa-kingdoms-sim-ai-test)

  add_executable(oa-kingdoms-sim-ai-step-test tests/step_test.cpp)
  target_link_libraries(oa-kingdoms-sim-ai-step-test PRIVATE oa-kingdoms-sim-ai oa-test-support
    oa-options)
  add_test(NAME kingdoms-sim-ai-step COMMAND oa-kingdoms-sim-ai-step-test)
endif()
