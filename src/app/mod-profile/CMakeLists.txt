# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A folder's oamod.yaml found and resolved with the settings it binds, the
# mod folders a game folder offers, the layout a profile sets, and the --mod
# and --print-profile options, and the archive discovery a profile sets. One
# loader for every game: the game id is an argument.
oa_add_module_library(oa-app-mod-profile src/mod_profile_loader.cpp src/mod_folder.cpp
  PUBLIC oa-data-mod-profile oa-formats-hpi oa-platform-preferences
  PRIVATE oa-options)

if(BUILD_TESTING)
  # A folder's profile found without case, the profile printed with its
  # hashes, the layout a profile sets, and the errors of one the engine
  # cannot use.
  oa_add_module_test(app-mod-profile tests/mod_profile_loader_test.cpp
    PRIVATE oa-app-mod-profile oa-app-game-files-folder oa-app-profile-data-layout oa-test-support
      oa-options)
endif()
