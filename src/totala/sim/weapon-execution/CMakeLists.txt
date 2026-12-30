# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-weapon-execution src/weapon_execution.cpp src/weapon_launch.cpp
  src/interceptor.cpp src/projectile_contact.cpp src/projectile_pool.cpp src/retaliation.cpp
  PUBLIC oa-sim-combat-state oa-data-match-rules oa-sim-unit-health oa-sim-projectiles-shared
    oa-core-types oa-base-game-math oa-sim-unit-movement oa-options
  PRIVATE oa-sim-unit-events)
if(BUILD_TESTING)
  oa_add_module_test(weapon-execution tests/weapon_execution_test.cpp
    PRIVATE oa-sim-weapon-execution oa-test-support)
  oa_add_module_test(weapon-launch tests/weapon_launch_test.cpp
    PRIVATE oa-sim-weapon-execution oa-sim-projectiles-shared)
  add_executable(oa-interceptor-test tests/interceptor_test.cpp)
  target_link_libraries(oa-interceptor-test PRIVATE oa-sim-weapon-execution)
  add_test(NAME weapon-interceptor COMMAND oa-interceptor-test)
  add_executable(oa-projectile-contact-test tests/projectile_contact_test.cpp)
  target_link_libraries(oa-projectile-contact-test PRIVATE oa-sim-weapon-execution)
  add_test(NAME weapon-projectile-contact COMMAND oa-projectile-contact-test)
  add_executable(oa-projectile-pool-test tests/projectile_pool_test.cpp)
  target_link_libraries(oa-projectile-pool-test PRIVATE oa-sim-weapon-execution)
  add_test(NAME weapon-projectile-pool COMMAND oa-projectile-pool-test)
  add_executable(oa-retaliation-test tests/retaliation_test.cpp)
  target_link_libraries(oa-retaliation-test PRIVATE oa-sim-weapon-execution)
  add_test(NAME weapon-retaliation COMMAND oa-retaliation-test)
endif()
