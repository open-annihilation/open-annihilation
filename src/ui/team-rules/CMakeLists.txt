# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Team, start position and computer player name rules of a battle room, for
# both games.
oa_add_module_library(oa-ui-team-rules src/team_rules.cpp
  PUBLIC oa-base-layout
  PRIVATE oa-options)
if(BUILD_TESTING)
  oa_add_module_test(ui-team-rules tests/team_rules_test.cpp PRIVATE oa-ui-team-rules oa-options)
endif()
