# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-data-mission-types src/mission_types.cpp PUBLIC oa-options)
if(BUILD_TESTING)
  oa_add_module_test(mission-types tests/missions_test.cpp PRIVATE oa-data-mission-types)
endif()
