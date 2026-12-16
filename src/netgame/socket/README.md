# Network sockets

Both games link `oa-netgame-socket` for the TCP and UDP driver of the
[DirectPlay session](../transport/include/oa/netgame/transport/session.hpp).
The driver uses the same bounded connection buffers and port ranges for both games.
The session supplies each game's identity and rules.

Allocate one [Host](include/oa/netgame/socket/socket_host.hpp) on the heap
per peer. Open it with `host_open`, give `host_session_backend` to the session,
service the sockets with `host_pump` and finish with `host_close`. A host
answers searches only after the enumeration socket has bound successfully.
Only one process can host on a given address and enumeration port at a time.
A client can use a specific IPv4 address or search the local networks.

The driver also serves [byte streams](include/oa/netgame/socket/stream_socket.hpp).
The existing `net-dplay-loopback`, `net-socket-search`, `net-host-bind`,
`net-overlay-join` and `net-stream-socket` tests cover the driver.
