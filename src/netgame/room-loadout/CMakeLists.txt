# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A battle-room host's mutator list in the presence record, and a guest's
# build of that list. Both games' rooms send and take the host's list here.
add_library(oa-netgame-room-loadout src/room_loadout.cpp)
add_library(oa::netgame::room_loadout ALIAS oa-netgame-room-loadout)
target_include_directories(oa-netgame-room-loadout PUBLIC include)
target_compile_features(oa-netgame-room-loadout PUBLIC cxx_std_20)
target_link_libraries(oa-netgame-room-loadout
  PUBLIC oa-netgame-transport oa-data-mutators oa-base-sha256
  PRIVATE oa-data-mutator-library oa-formats-oamut)
