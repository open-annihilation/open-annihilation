# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The .mute and .unmute lines (ui.player-mute) over a game's player slots.
oa_add_module_library(oa-ui-player-mutes src/player_mutes.cpp)

if(BUILD_TESTING)
  oa_add_module_test(ui-player-mutes tests/player_mutes_test.cpp
    PRIVATE oa-ui-player-mutes oa-test-support)
endif()
