# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Network play's transport and wire formats: the condenser and its frames,
# records, bitstream and unit-state codecs, the DirectPlay 4 core protocol
# over TCP/IP, TA's session layer, the player slots and the sockets
# (socket/socket_host.cpp, the one source that calls the system's socket
# functions). The session, frame, condenser and wire rules live in
# transport/, which both games may call. The modules below build the match,
# the multiplayer frontend states and the network console commands on it.
add_subdirectory(transport)
add_subdirectory(match-records)
add_library(oa-netgame
  network.cpp
  wire/records.cpp
  wire/unit_state.cpp
  wire/content_hash.cpp
  wire/private_channel.cpp
  wire/recorder_session.cpp
  wire/unicode_chat.cpp
  wire/presence.cpp
  players/player_slots.cpp)
add_library(oa::netgame ALIAS oa-netgame)
target_link_libraries(oa-netgame PRIVATE oa-base-game-math oa-base-text oa-present)
target_include_directories(oa-netgame PUBLIC include)
target_link_libraries(oa-netgame PUBLIC oa-netgame-transport oa-netgame-match-records
  oa-base-bytes oa-formats-sqsh oa-options oa-core-types
  PRIVATE oa-base-game-loop)
# The sockets, and the system library they need on Windows.
add_subdirectory(socket)
if(WIN32)
  if(OA_WINDOWS_95)
    # Windows 95 ships Winsock 1.1. Winsock 2 arrived with an update to it and
    # with Windows 98, so ws2_32.dll is not on a Windows 95 CD at all.
    target_link_libraries(oa-netgame PUBLIC wsock32)
  else()
    target_link_libraries(oa-netgame PUBLIC ws2_32)
  endif()
endif()

# The frame commands: condenser frames decoded, re-encoded, stored and
# encoded.
add_executable(oa-netgame-tool tools/net_tool.cpp)
target_link_libraries(oa-netgame-tool PRIVATE oa-netgame oa-platform-shims oa-options)
# A DirectPlay peer run by hand: hosts or joins a session and prints what it
# receives.
add_executable(oa-netgame-dplay-peer tools/dplay_peer.cpp)
target_link_libraries(oa-netgame-dplay-peer PRIVATE oa-netgame)

if(BUILD_TESTING)
  add_executable(oa-netgame-test tests/network_test.cpp)
  target_link_libraries(oa-netgame-test PRIVATE oa-netgame)
  add_test(NAME network COMMAND oa-netgame-test)
  set_tests_properties(network PROPERTIES TIMEOUT 30)

  add_executable(oa-netgame-wire-test tests/net_wire_test.cpp)
  target_link_libraries(oa-netgame-wire-test PRIVATE oa-netgame oa-formats-tad)
  add_test(NAME net-wire COMMAND oa-netgame-wire-test)
  set_tests_properties(net-wire PROPERTIES TIMEOUT 60)

  add_executable(oa-netgame-dplay-test tests/dplay_protocol_test.cpp)
  target_link_libraries(oa-netgame-dplay-test PRIVATE oa-netgame)
  add_test(NAME net-dplay-protocol COMMAND oa-netgame-dplay-test)
  set_tests_properties(net-dplay-protocol PROPERTIES TIMEOUT 30)

  add_executable(oa-netgame-loopback-test tests/dplay_loopback_test.cpp)
  target_link_libraries(oa-netgame-loopback-test PRIVATE oa-base-text oa-netgame)
  add_test(NAME net-dplay-loopback COMMAND oa-netgame-loopback-test)
  set_tests_properties(net-dplay-loopback PROPERTIES TIMEOUT 60)

  # A client finds and joins a host through installed routes, on free ports.
  add_executable(oa-netgame-overlay-join-test tests/overlay_join_test.cpp)
  target_link_libraries(oa-netgame-overlay-join-test PRIVATE oa-netgame)
  add_test(NAME net-overlay-join COMMAND oa-netgame-overlay-join-test)
  set_tests_properties(net-overlay-join PROPERTIES TIMEOUT 60)

  add_executable(oa-netgame-socket-search-test tests/socket_search_test.cpp)
  target_link_libraries(oa-netgame-socket-search-test PRIVATE oa-netgame)
  add_test(NAME net-socket-search COMMAND oa-netgame-socket-search-test)
  set_tests_properties(net-socket-search PROPERTIES TIMEOUT 30)

  # A refused enumeration port names itself, and the system's reason, on standard error.
  add_executable(oa-netgame-host-bind-test tests/host_bind_test.cpp)
  target_link_libraries(oa-netgame-host-bind-test PRIVATE oa-netgame)
  add_test(NAME net-host-bind COMMAND oa-netgame-host-bind-test)
  set_tests_properties(net-host-bind PROPERTIES TIMEOUT 30)

  add_executable(oa-netgame-stream-socket-test tests/stream_socket_test.cpp)
  target_link_libraries(oa-netgame-stream-socket-test PRIVATE oa-netgame oa-test-support)
  add_test(NAME net-stream-socket COMMAND oa-netgame-stream-socket-test)
  set_tests_properties(net-stream-socket PROPERTIES TIMEOUT 60)

  # Malformed and mutated messages, frames, records and recordings; .tad
  # recordings given as arguments, or directories of them, join the seeds.
  add_executable(oa-netgame-wire-malformed-test tests/wire_malformed_test.cpp)
  target_link_libraries(oa-netgame-wire-malformed-test PRIVATE oa-netgame oa-formats-tad oa-test-support)
  add_test(NAME net-wire-malformed COMMAND oa-netgame-wire-malformed-test)
  set_tests_properties(net-wire-malformed PROPERTIES TIMEOUT 120)

  # The wire forms a mod profile's network rules add.
  add_executable(oa-netgame-wire-rules-test tests/wire_rules_test.cpp)
  target_link_libraries(oa-netgame-wire-rules-test PRIVATE oa-netgame)
  add_test(NAME net-wire-rules COMMAND oa-netgame-wire-rules-test)
  set_tests_properties(net-wire-rules PROPERTIES TIMEOUT 30)

  # Unicode chat's announcement, forms and parts.
  add_executable(oa-netgame-unicode-chat-test tests/unicode_chat_test.cpp)
  target_link_libraries(oa-netgame-unicode-chat-test PRIVATE oa-netgame)
  add_test(NAME net-unicode-chat COMMAND oa-netgame-unicode-chat-test)
  set_tests_properties(net-unicode-chat PROPERTIES TIMEOUT 30)

  # The presence record OA machines exchange.
  add_executable(oa-netgame-presence-test tests/presence_test.cpp)
  target_link_libraries(oa-netgame-presence-test PRIVATE oa-netgame oa-data-mutators)
  add_test(NAME net-presence COMMAND oa-netgame-presence-test)
  set_tests_properties(net-presence PROPERTIES TIMEOUT 30)

  # The condenser's datagram envelope, pinned for every platform.
  add_executable(oa-netgame-condenser-golden-test tests/condenser_golden_test.cpp)
  target_link_libraries(oa-netgame-condenser-golden-test PRIVATE oa-netgame)
  add_test(NAME net-condenser-golden COMMAND oa-netgame-condenser-golden-test)
  set_tests_properties(net-condenser-golden PROPERTIES TIMEOUT 30)

  # Session bytes a 3.1c client sends, pinned against stored hex. The lobby
  # library is linked so the test hosts a session the way the game does.
  add_executable(oa-netgame-session-golden-test tests/session_golden_test.cpp)
  target_link_libraries(oa-netgame-session-golden-test PRIVATE oa-netgame oa-netgame-match
    oa-test-support)
  target_compile_definitions(oa-netgame-session-golden-test PRIVATE
    OA_SESSION_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")
  add_test(NAME net-session-golden COMMAND oa-netgame-session-golden-test)
  set_tests_properties(net-session-golden PROPERTIES TIMEOUT 60)

endif()

if(WIN32)
  set(oa_netgame_executables oa-netgame-tool oa-netgame-dplay-peer)
  if(BUILD_TESTING)
    list(APPEND oa_netgame_executables oa-netgame-test oa-netgame-stream-socket-test oa-netgame-host-bind-test)
  endif()
  foreach(target IN LISTS oa_netgame_executables)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} "-DDLLS=$<TARGET_RUNTIME_DLLS:${target}>"
        "-DDEST=$<TARGET_FILE_DIR:${target}>" -P "${PROJECT_SOURCE_DIR}/tools/copy_runtime.cmake")
  endforeach()
endif()

# The fixture's library serves --check-map-pack-lists. Its tool and test are
# built only with the tests (http-fixture/CMakeLists.txt).
if(BUILD_TESTING OR OA_SELF_CHECKS)
  add_subdirectory(http-fixture)
endif()

# Fetches catalogues and packages over plain HTTP.
add_subdirectory(http)

add_subdirectory(replication)
add_subdirectory(match)

# Transport parameters of a ten-seat game: the unit cases, and the corpus
# cases, which skip when OA_KINGDOMS_CORPUS_DIR is unset or not a directory.
if(BUILD_TESTING)
  add_executable(oa-netgame-transport-parameters-test tests/kingdoms_transport_test.cpp)
  target_link_libraries(oa-netgame-transport-parameters-test PRIVATE oa-netgame-match oa-base-zstd
    oa-platform-shims)
  add_test(NAME kingdoms-transport COMMAND oa-netgame-transport-parameters-test)
  set_tests_properties(kingdoms-transport PROPERTIES TIMEOUT 60)
  add_test(NAME kingdoms-transport-data COMMAND oa-netgame-transport-parameters-test --corpus)
  set_tests_properties(kingdoms-transport-data PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

add_subdirectory(frontend)
add_subdirectory(console)
add_subdirectory(sync)
add_subdirectory(messages)
