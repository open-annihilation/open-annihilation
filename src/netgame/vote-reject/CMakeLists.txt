# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The votes to reject a player (network.vote-reject). Each game carries the
# votes in its own messages and removes the player itself.
oa_add_module_library(oa-netgame-vote-reject src/vote_reject.cpp)

if(BUILD_TESTING)
  oa_add_module_test(netgame-vote-reject tests/vote_reject_test.cpp
    PRIVATE oa-netgame-vote-reject oa-test-support)
endif()
