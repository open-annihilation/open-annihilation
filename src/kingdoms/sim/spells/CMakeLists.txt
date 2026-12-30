# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms spells. God timing is read with the other definitions.
# Selected mana is filled or cleared for the units the local player has selected.
oa_add_module_library(oa-kingdoms-sim-spells src/mana.cpp
  PUBLIC oa::kingdoms::core::unit
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-spells tests/god_timing_test.cpp
    PRIVATE oa-kingdoms-sim-spells oa::kingdoms::data::defs_misc oa-test-support oa-options)
  oa_add_module_test(kingdoms-sim-spells-mana tests/mana_test.cpp
    PRIVATE oa-kingdoms-sim-spells oa-test-support oa-options)
endif()
