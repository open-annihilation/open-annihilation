# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-sim-profile src/profile.cpp PUBLIC oa-core-types PRIVATE oa-options)
if(BUILD_TESTING)
  oa_add_module_test(sim-profile tests/profile_test.cpp PRIVATE oa-sim-profile oa-options)
endif()
