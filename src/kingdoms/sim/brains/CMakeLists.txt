# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A digest of a Kingdoms match. A brain is seated by the shared host.
oa_add_module_library(oa-kingdoms-sim-brains src/match.cpp PRIVATE oa-base-fnv1a oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-brains-match tests/match_test.cpp
    PRIVATE oa-kingdoms-sim-brains oa-test-support oa-options)
endif()
