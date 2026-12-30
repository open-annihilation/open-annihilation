# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms menus outside a battle: message boxes, the game list, the players
# and maps, the options and the lobby.
oa_add_module_library(oa-kingdoms-ui-frontend
  src/dialogs.cpp
  src/lobby.cpp
  src/messages.cpp
  src/options.cpp
  src/profiles.cpp
  src/reject.cpp
  src/screens.cpp
  src/startup.cpp
  PUBLIC oa-kingdoms-core-game oa-kingdoms-core-ui oa-kingdoms-core-net oa-kingdoms-platform
    oa-netgame-transport oa-kingdoms-data-tdf
  PRIVATE oa-options oa-base-text)

# The players' folders, shared by the campaign's name box and the skirmish's.
oa_add_module_library(oa-kingdoms-ui-frontend-players src/player_folders.cpp
  PRIVATE oa-base-text oa-formats-tdf oa-platform-shims oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-frontend-players tests/player_folders_test.cpp
    PRIVATE oa-kingdoms-ui-frontend-players oa-test-support oa-options)

  oa_add_module_test(kingdoms-ui-frontend
    tests/dialogs_test.cpp
    tests/messages_test.cpp
    tests/options_test.cpp
    tests/profiles_test.cpp
    tests/screens_test.cpp
    tests/startup_test.cpp
    PRIVATE oa-kingdoms-ui-frontend oa-test-support oa-options oa-boneyards-toolkit oa-formats-hpi
      oa-test-game-data)
  oa_kingdoms_game_data_tests(kingdoms-ui-frontend)

  oa_add_module_test(kingdoms-ui-frontend-06 tests/lobby_test.cpp
    PRIVATE oa-kingdoms-ui-frontend oa-test-support)
  oa_add_module_test(kingdoms-ui-frontend-09 tests/reject_test.cpp
    PRIVATE oa-kingdoms-ui-frontend oa-test-support)
endif()
