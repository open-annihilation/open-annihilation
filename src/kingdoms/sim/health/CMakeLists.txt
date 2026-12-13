# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit experience. A veteran level becomes stored experience for a
# unit that gains veteran levels and has no numeric level override.
add_library(oa-kingdoms-sim-health src/sim-health-01.cpp)
add_library(oa::kingdoms::sim::health ALIAS oa-kingdoms-sim-health)
target_include_directories(oa-kingdoms-sim-health PUBLIC include)
target_link_libraries(oa-kingdoms-sim-health
  PUBLIC
    oa::kingdoms::core::unit
  PRIVATE
    oa::base::game_math
    oa-options)
target_compile_features(oa-kingdoms-sim-health PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-health-test tests/sim-health-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-health-test
    PRIVATE
      oa-kingdoms-sim-health
      oa::kingdoms::core::unit
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-health COMMAND oa-kingdoms-sim-health-test)
endif()
