# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms unit experience. A veteran level becomes stored experience for a
# unit that gains veteran levels and has no numeric level override.
oa_add_module_library(oa-kingdoms-sim-health src/experience.cpp
  PUBLIC oa::kingdoms::core::unit oa::data::match_rules
  PRIVATE oa::base::game_math oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-health tests/experience_test.cpp
    PRIVATE oa-kingdoms-sim-health oa::kingdoms::core::unit oa-test-support oa-options)
endif()
