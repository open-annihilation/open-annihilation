# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms mission and skirmish rules. The map script, its triggers and the
# mission commands have bodies. The victory checks share the mission rules.
add_library(oa-kingdoms-sim-scenario
  src/sim-mission-01.cpp
  src/sim-mission-02.cpp
  src/sim-mission-03.cpp)
add_library(oa::kingdoms::sim::scenario ALIAS oa-kingdoms-sim-scenario)
target_include_directories(oa-kingdoms-sim-scenario PUBLIC include)
target_link_libraries(oa-kingdoms-sim-scenario
  PUBLIC
    oa::kingdoms::core::unit
    oa::kingdoms::core::game
    oa::data::save_bank
    oa::kingdoms::sim::core
    oa::kingdoms::sim::map
    oa::kingdoms::sim::orders
    oa::kingdoms::sim::visibility
  PRIVATE
    oa::base::game_math
    oa::base::rand15
    oa::data::mission_bind
    oa::formats::tdf
    oa::sim::victory
    oa-options)
target_compile_features(oa-kingdoms-sim-scenario PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-scenario-test
    tests/sim-mission-01_test.cpp
    tests/sim-mission-02_test.cpp
    tests/sim-mission-03_test.cpp)
  target_link_libraries(oa-kingdoms-sim-scenario-test
    PRIVATE
      oa-kingdoms-sim-scenario
      oa::base::rand15
      oa::data::mission_bind
      oa::formats::tdf
      oa::sim::victory
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-scenario COMMAND oa-kingdoms-sim-scenario-test)
endif()
