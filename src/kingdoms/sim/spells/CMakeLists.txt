# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms spells. God timing is read with the other definitions.
# Selected mana is filled or cleared for the units the local player has selected.
add_library(oa-kingdoms-sim-spells src/sim-spells-01.cpp src/sim-spells-02.cpp)
add_library(oa::kingdoms::sim::spells ALIAS oa-kingdoms-sim-spells)
target_include_directories(oa-kingdoms-sim-spells PUBLIC include)
target_link_libraries(oa-kingdoms-sim-spells
  PUBLIC
    oa::kingdoms::core::unit
  PRIVATE
    oa-options)
target_compile_features(oa-kingdoms-sim-spells PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-spells-test tests/sim-spells-01_test.cpp)
  target_link_libraries(oa-kingdoms-sim-spells-test
    PRIVATE
      oa-kingdoms-sim-spells
      oa::kingdoms::data::defs_misc
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-spells COMMAND oa-kingdoms-sim-spells-test)

  add_executable(oa-kingdoms-sim-spells-mana-test tests/sim-spells-02_test.cpp)
  target_link_libraries(oa-kingdoms-sim-spells-mana-test
    PRIVATE
      oa-kingdoms-sim-spells
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-sim-spells-mana COMMAND oa-kingdoms-sim-spells-mana-test)
endif()
