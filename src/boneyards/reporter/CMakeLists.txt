# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The match report the Boneyards keeps of a network game: the score, player
# and settings tables it assembles from the Player records, and their
# uploads through hooks and to the reporting library. The Boneyards'
# extension drives it through the report hooks of network play's extension
# API (src/netgame/app/boneyards_report.cpp).
oa_add_module_library(oa-boneyards-reporter STATIC src/reporter.cpp
  PUBLIC oa-core-types
  PRIVATE oa-netgame-match-records oa-data-campaign oa-sim-simulation-state
    oa-ui-frontend-multiplayer oa-options)

if(BUILD_TESTING)
  oa_add_module_test(boneyards-reporter tests/reporter_test.cpp
    PRIVATE oa-boneyards-reporter oa-data-campaign oa-ui-frontend-multiplayer oa-options)
  set_tests_properties(boneyards-reporter PROPERTIES TIMEOUT 60)
endif()
