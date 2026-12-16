# Kingdoms network transport

Target `oa-kingdoms-netgame-transport`, header `oa/kingdoms/netgame/transport.hpp`, namespace `oa::kingdoms::netgame::transport`.

`net_count_datagram` updates the session's shared `oa::netgame::TrafficStats`.
A zero direction counts a received datagram and any other value counts a
sent one. A positive condensed length also advances the condensed byte total.
`kingdoms-netgame-transport-01` checks both directions and 32-bit wraparound.

The condenser uses the shared network transport for staging, compression,
delivery, retries and the join block size. Guaranteed sends bypass simulated
loss. The packet pump reads direct traffic through the session. For framed
traffic the caller supplies the record receiver, which counts its own datagrams.
The owner reserves packet storage and the pump grows the capacity within it.

Two cases remain pending. The shared stage reserves three bytes for the
header and refuses payloads above 2797 bytes. The shared decoder rejects
empty datagrams and bodies too large for its storage.

The join word starts at 17. The send path stages one frame and retains the
destination after sending. The receive path uses the ten playable seats to
reclaim slots and the Kingdoms record lengths to split frames. A fresh frame
spreads records from the previous frame tick. A busy ring brings its records
due immediately and leaves the new frame for retry.

`kingdoms-netgame-transport-03` checks the join word, sends, seat lookup,
record sizes, tick spacing, wraparound and queue limits. The shared storage
has no retained send pool or separate allocation and release of receive
buffers. Rebinding a slot clears its ring. Delivery of parked frames and
the connection to the packet pump remain pending.

Each unit has a header, a source and a test.

| Unit | Header | Source |
| --- | --- | --- |
| route | `transport/route.hpp` | `src/net-transport-01.cpp` |
| condenser | `transport/condenser.hpp` | `src/net-transport-02.cpp` |
| receive | `transport/receive.hpp` | `src/net-transport-03.cpp` |
| session | `transport/session.hpp` | `src/net-transport-04.cpp` |
| compress | `transport/compress.hpp` | `src/net-transport-05.cpp` |

`not_implemented` prints `not implemented:` and a name, then ends the program.

`kingdoms-netgame-transport` prints those names and checks that the call ends the program.
