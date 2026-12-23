# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The pool of whole pieces an explode throws. The piece type supplies the
# stride and the field positions; the caller supplies gravity, the bounce,
# and the landing and splash effects.
add_library(oa-sim-debris-pool INTERFACE)
add_library(oa::sim::debris_pool ALIAS oa-sim-debris-pool)
target_include_directories(oa-sim-debris-pool INTERFACE include)
target_compile_features(oa-sim-debris-pool INTERFACE cxx_std_20)
target_link_libraries(oa-sim-debris-pool INTERFACE oa-base-game-math)
target_link_libraries(oa-sim-debris-pool INTERFACE oa-options)
if(BUILD_TESTING)
  add_executable(oa-sim-debris-pool-test tests/debris_pool_test.cpp)
  target_link_libraries(oa-sim-debris-pool-test PRIVATE oa-sim-debris-pool oa-test-support)
  add_test(NAME debris-pool COMMAND oa-sim-debris-pool-test)
endif()
