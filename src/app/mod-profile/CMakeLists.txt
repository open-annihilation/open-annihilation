# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A folder's oamod.yaml found and resolved with the settings it binds, the
# mod folders a game folder offers, the layout a profile sets, and the --mod
# and --print-profile options. One loader for every game: the game id is an
# argument. Total Annihilation's archive discovery is discovery_plan_of in
# oa/app/mod_profile_loader.hpp.
add_library(oa-app-mod-profile src/mod_profile_loader.cpp src/mod_folder.cpp)
add_library(oa::app::mod_profile ALIAS oa-app-mod-profile)
target_include_directories(oa-app-mod-profile PUBLIC include)
target_compile_features(oa-app-mod-profile PUBLIC cxx_std_20)
target_link_libraries(oa-app-mod-profile
  PUBLIC oa-data-mod-profile oa-formats-hpi oa-platform-preferences
  PRIVATE oa-options)

if(BUILD_TESTING)
  # A folder's profile found without case, the profile printed with its
  # hashes, the layout a profile sets, and the errors of one the engine
  # cannot use. The archive discovery a profile sets is the Total
  # Annihilation header this test includes.
  add_executable(oa-app-mod-profile-test tests/mod_profile_loader_test.cpp)
  target_link_libraries(oa-app-mod-profile-test PRIVATE oa-app-mod-profile oa-app-game-directory
    oa-app-headers oa-test-support oa-options)
  add_test(NAME app-mod-profile COMMAND oa-app-mod-profile-test)
endif()
