# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Choosing a game and switching to the other one in this process.
oa_add_module_library(oa-app-game-switch src/game_switch.cpp src/float_mode.cpp
  PUBLIC oa-base-float-precision oa-platform-preferences
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(app-game-switch tests/game_switch_test.cpp
    PRIVATE oa-app-game-switch oa-test-support oa-options)
endif()
