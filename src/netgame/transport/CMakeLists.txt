# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The session, frame, condenser and wire rules both games share. Record
# lengths, identity and version words are parameters. A null record layout
# reads the 3.1c tables.
add_library(oa-netgame-transport
  src/bitstream.cpp
  src/condenser.cpp
  src/dplay.cpp
  src/engine.cpp
  src/frame.cpp
  src/measured.cpp
  src/presence.cpp
  src/protocol.cpp
  src/route_batch.cpp
  src/session.cpp
  src/wire_length.cpp)
add_library(oa::netgame::transport ALIAS oa-netgame-transport)
target_include_directories(oa-netgame-transport PUBLIC include)
target_compile_features(oa-netgame-transport PUBLIC cxx_std_20)
target_link_libraries(oa-netgame-transport
  PUBLIC oa-base-bytes oa-options
  PRIVATE oa-base-game-loop oa-formats-content-needs oa-formats-sqsh)

if(BUILD_TESTING)
  add_executable(oa-netgame-transport-shape-test tests/record_shape_test.cpp)
  target_link_libraries(oa-netgame-transport-shape-test PRIVATE oa-netgame-transport)
  add_test(NAME net-transport-record-shape COMMAND oa-netgame-transport-shape-test)
  set_tests_properties(net-transport-record-shape PROPERTIES TIMEOUT 30)
endif()
