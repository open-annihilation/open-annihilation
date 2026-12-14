# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit scripts. The call group clamps a turn, packs piece angles,
# answers QueryBlood, updates the sea occupy code and flies detached pieces.
add_library(oa-kingdoms-sim-script
  src/script.cpp
  src/sim-script-01.cpp
  src/sim-script-02.cpp
  src/sim-script-03.cpp
  src/sim-script-06.cpp
  src/sim-script-07.cpp
  src/sim-script-08.cpp)
add_library(oa::kingdoms::sim::script ALIAS oa-kingdoms-sim-script)
target_include_directories(oa-kingdoms-sim-script PUBLIC include)
target_link_libraries(oa-kingdoms-sim-script
  PUBLIC
    oa::base::game_math
    oa::formats::cob
    oa::kingdoms::core::game
    oa::kingdoms::core::unit
    oa::kingdoms::sim::map
    # The match core publishes movement and orders together. Keep their
    # archives in the same order for callers that start in movement.
    oa::kingdoms::sim::core
    oa::sim::debris_pool
    oa::sim::script_checksum
    oa::sim::script_vm
  PRIVATE
    oa::sim::piece_query
    oa::sim::occupy
    oa::sim::unit_script
    oa-options)
target_compile_features(oa-kingdoms-sim-script PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-script-test
    tests/sim-script-01_test.cpp
    tests/sim-script-02_test.cpp
    tests/sim-script-03_test.cpp
    tests/sim-script-06_test.cpp
    tests/sim-script-07_test.cpp
    tests/sim-script-08_test.cpp)
  target_link_libraries(oa-kingdoms-sim-script-test
    PRIVATE
      oa-kingdoms-sim-script
      oa::base::bytes
      oa::formats::cob
      oa::kingdoms::sim::core
      oa::sim::debris_pool
      oa::sim::script_state
      oa::sim::script_vm
      oa::sim::unit_script
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-script COMMAND oa-kingdoms-sim-script-test)
endif()
