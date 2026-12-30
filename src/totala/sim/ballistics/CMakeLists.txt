# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Weapon ballistics: the flags and aim solutions the combat state and the
# weapons read.
oa_add_module_library(oa-sim-ballistics src/ballistic.cpp PUBLIC oa-base-game-math oa-options)
if(BUILD_TESTING)
  add_executable(oa-combat-ballistic-test tests/ballistic_test.cpp)
  target_link_libraries(oa-combat-ballistic-test PRIVATE oa-sim-ballistics oa-base-sha256)
  add_test(NAME combat-state-ballistic COMMAND oa-combat-ballistic-test)
endif()
