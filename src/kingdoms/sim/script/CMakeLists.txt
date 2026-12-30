# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit scripts. The call group clamps a turn, packs piece angles,
# answers QueryBlood, updates the sea occupy code and flies detached pieces.
oa_add_module_library(oa-kingdoms-sim-script
  src/script.cpp
  src/binding.cpp
  src/calls.cpp
  src/machine.cpp
  src/pieces.cpp
  src/program.cpp
  src/unit_host.cpp
  src/values.cpp
  PUBLIC
    oa::base::game_math
    oa::formats::cob
    oa::kingdoms::core::combat
    oa::kingdoms::core::game
    oa::kingdoms::core::unit
    oa::kingdoms::sim::map
    # The match core publishes movement and orders together. Keep their
    # archives in the same order for callers that start in movement.
    oa::kingdoms::sim::core
    oa::sim::debris_pool
    oa::sim::script_checksum
    oa::sim::script_vm
    oa::sim::unit_script
  PRIVATE
    oa::base::text
    oa::sim::air_flight_shared
    oa::sim::piece_query
    oa::sim::occupy
    oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-script-host tests/unit_host_test.cpp
    PRIVATE oa-kingdoms-sim-script oa::sim::script_state oa::sim::unit_script oa-formats-hpi
      oa-test-support oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-sim-script-host-data
    oa-kingdoms-sim-script-host-test --data)

  oa_add_module_test(kingdoms-sim-script
    tests/calls_test.cpp
    tests/machine_test.cpp
    tests/pieces_test.cpp
    tests/program_test.cpp
    tests/values_test.cpp
    tests/wind_test.cpp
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
  oa_add_module_test(kingdoms-sim-script-binding tests/binding_test.cpp
    PRIVATE oa-kingdoms-sim-script oa::base::bytes oa-test-support oa-options)
endif()
