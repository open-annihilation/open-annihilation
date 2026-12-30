# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Relay tunnel: the frame codec, the handshake and the resumable stream.
oa_add_module_library(oa-boneyards-tunnel
  src/hmac.cpp
  src/overlay_route.cpp
  src/stream.cpp
  src/tunnel.cpp
  src/wire.cpp
  PUBLIC oa-options oa-base-sha256 oa-boneyards-client oa-netgame-socket)

if(BUILD_TESTING)
  oa_add_module_test(boneyards-tunnel-wire tests/wire_test.cpp
    PRIVATE oa-boneyards-tunnel oa-test-support)
  oa_add_module_test(boneyards-tunnel-hmac tests/hmac_test.cpp
    PRIVATE oa-boneyards-tunnel oa-test-support)
  oa_add_module_test(boneyards-tunnel-stream tests/stream_test.cpp
    PRIVATE oa-boneyards-tunnel oa-test-support)

  oa_add_module_test(boneyards-tunnel-session tests/session_test.cpp
    PRIVATE oa-boneyards-tunnel oa-test-support)
  set_tests_properties(boneyards-tunnel-session PROPERTIES TIMEOUT 60)

  oa_add_module_test(boneyards-tunnel-route tests/route_test.cpp
    PRIVATE oa-boneyards-tunnel oa-test-support)
  set_tests_properties(boneyards-tunnel-route PROPERTIES TIMEOUT 60)

  # The launch check runs this on 127.0.0.1. It is not a test of its own.
  add_executable(oa-boneyards-test-relay tests/relay_main.cpp)
  target_link_libraries(oa-boneyards-test-relay PRIVATE oa-boneyards-tunnel)
endif()
