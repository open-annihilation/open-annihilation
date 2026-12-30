# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Game folders found where GOG, Steam, Heroic, Lutris or Bottles put them,
# from the libraries and lists those programs keep, read within fixed bounds
# (game_installs.hpp).
oa_add_module_library(oa-platform-game-installs src/game_installs.cpp src/library_files.cpp
  PUBLIC oa-platform-preferences
  PRIVATE oa-platform-shims oa-options)

if(BUILD_TESTING)
  # Synthetic home folders built in a temporary folder, and the readers of
  # each library file, malformed ones included.
  oa_add_module_test(platform-game-installs tests/game_installs_test.cpp
    PRIVATE oa-platform-game-installs oa-test-support oa-options)
endif()
# The copy of a 0.7 home folder is src/app/game-files/tests/installed_release_test.cpp. It calls
# this library and the application's lookups, which are defined after this directory.
