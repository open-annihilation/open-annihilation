# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# What a battle room's machines say of the host's mutator list in their
# presence records, and a guest's build of that list, for both games' rooms.
add_library(oa-netgame-room-loadout src/room_loadout.cpp)
add_library(oa::netgame::room_loadout ALIAS oa-netgame-room-loadout)
target_include_directories(oa-netgame-room-loadout PUBLIC include)
target_compile_features(oa-netgame-room-loadout PUBLIC cxx_std_20)
target_link_libraries(oa-netgame-room-loadout
  PUBLIC oa-netgame-transport oa-data-mutators oa-base-sha256 oa-formats-oamut
  PRIVATE oa-data-mutator-library)

if(BUILD_TESTING)
  # The bytes each machine of a battle room says of the host's list.
  add_executable(oa-netgame-room-loadout-test tests/room_record_test.cpp)
  target_link_libraries(oa-netgame-room-loadout-test PRIVATE oa-netgame-room-loadout
    oa-formats-oamut oa-test-support)
  add_test(NAME net-room-record COMMAND oa-netgame-room-loadout-test)
  set_tests_properties(net-room-record PROPERTIES TIMEOUT 30)
endif()
