# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms building sites. A click accepts or refuses the site under the
# pointer and plays the matching sound. No routine is declared.
add_library(oa-kingdoms-sim-construction src/sim-build-01.cpp)
add_library(oa::kingdoms::sim::construction ALIAS oa-kingdoms-sim-construction)
target_include_directories(oa-kingdoms-sim-construction PUBLIC include)
target_link_libraries(oa-kingdoms-sim-construction PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-construction PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-construction-test tests/sim-build-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-construction-test
    PRIVATE
      oa-kingdoms-sim-construction
      oa::kingdoms::core::game
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-construction COMMAND oa-kingdoms-sim-construction-test)
endif()
