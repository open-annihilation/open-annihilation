# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-effect-particles src/particles.cpp src/explosions.cpp
  PUBLIC oa-core-types oa-sim-sprite-animation oa-base-game-math oa-base-geometry
    oa-sim-unit-movement oa-data-limits oa-sim-debris-pool oa-sim-particles-shared)
if(TARGET oa-options)
  target_link_libraries(oa-sim-effect-particles PUBLIC oa-options)
endif()

if(BUILD_TESTING)
  oa_add_module_test(effect-particle-stream tests/particle_stream_test.cpp
    PRIVATE oa-sim-effect-particles oa-test-support)
  oa_add_module_test(effect-particles tests/particles_test.cpp PRIVATE oa-sim-effect-particles)
  oa_add_module_test(effect-explosions tests/explosions_test.cpp PRIVATE oa-sim-effect-particles)
endif()
