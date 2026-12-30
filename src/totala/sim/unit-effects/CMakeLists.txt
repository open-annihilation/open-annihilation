# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-unit-effects src/effects.cpp src/offline.cpp
  PUBLIC oa-sim-match-runtime
  PRIVATE oa-sim-particles-shared)
if(TARGET oa-options)
 target_link_libraries(oa-sim-unit-effects PUBLIC oa-options)
endif()
if(BUILD_TESTING)
 oa_add_module_test(unit-effects tests/effects_test.cpp PRIVATE oa-sim-unit-effects)
 oa_add_module_test(unit-effects-offline tests/offline_test.cpp
   PRIVATE oa-sim-unit-effects oa-test-match)
 # Shatters of the installed game's ARMPW and CORUWMEX models.
 oa_add_module_test(unit-effects-shatter tests/shatter_test.cpp
   PRIVATE oa-sim-unit-effects oa-present-model oa-formats-hpi oa-test-game-data oa-test-match)
 oa_game_data_tests(unit-effects-shatter)
 set_tests_properties(unit-effects-shatter PROPERTIES TIMEOUT 120)
endif()
