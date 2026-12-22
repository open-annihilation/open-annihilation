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

The condenser starts each LZ77 stream with a fresh 4096-byte window.
`kingdoms-netgame-transport-05` checks the shared SQSH codec's match choices,
flag groups, trailing byte and window wrap. The decoder also accepts an
initial dictionary. The encoder only supports a fresh window.

Two cases remain pending. The shared stage reserves three bytes for the
header and refuses payloads above 2797 bytes. The shared decoder rejects
empty datagrams and bodies too large for its storage.

The packet manager starts eleven channels and ten receive slots in
`KingdomsSendQueue`. The session owns their storage and supplies the
operations for player frames, channel timing, enqueueing and pool growth.
A busy pool grows by 800 packets until it holds at least 1700. A broadcast
frame carries the channel sequence and a directed frame carries −1.
`kingdoms-netgame-transport-06` checks these paths, shared traffic rates
and condenser storage, and the lobby's dotted address and status rules.
The session must bind each operation it uses before play.

The join word starts at 17. The send path stages one frame and retains the
destination after sending. The receive path uses the ten playable seats to
reclaim slots and the Kingdoms record lengths to split frames. A fresh frame
spreads records from the previous frame tick. A busy ring brings its records
due immediately and leaves the new frame for retry.

A room keeps one ring for each other player. It stamps and takes records on
the scaled display clock, so before that clock is bound they are due at once.
`kingdoms-app-lan-control` checks the ticks in which one datagram's updates
reach a match.

`kingdoms-netgame-transport-03` checks the join word, sends, seat lookup,
record sizes, tick spacing, wraparound and queue limits. The shared storage
has no retained send pool or separate allocation and release of receive
buffers. Rebinding a slot clears its ring. Delivery of parked frames and
the connection to the packet pump remain pending.

The session uses `oa::netgame::session` and its in-memory or socket backend.
`kingdoms-netgame-transport-04` exercises the shared calls with the Kingdoms
application identity, session flags and join data. It checks the sender,
recipient and delivery mode on the wire, receive retries, player changes
and leaving a game. The shared session keeps a boolean delivery setting
and up to 16 characters of the game name. It does not expose provider
handles, formatted error descriptions or a player address buffer.

`kingdoms-netgame-transport-corpus` reads every capture under
`OA_KINGDOMS_CORPUS_DIR`. Against the capture, resealing a datagram matches
its bytes, a stored datagram sent again matches its bytes, and a compressed
datagram sent again matches its bytes or differs by the engine finding
`compressed-clear-tail`: only the last byte differs. That byte is the
unused literal slot after the end marker, in the clear tail the checksum does
not cover, and no receiver reads it. The engine sends zero there when no
earlier literal of the frame filled the slot; the original sends a leftover
byte. `net_decode_condenser_frame` is compared with
`unwrap_frame`, the split records are compared with that opened frame, and a
datagram sent again is opened and compared with the same frame. Those checks
compare the engine with itself. The relay game `513a65dedcef72` uses the
same receive path when both pinned streams are in the recordings directory.
Without them
the test names that in-play check as owed. The test skips when the
recordings directory is unset.

Each unit has a header, a source and a test.

| Unit | Header | Source |
| --- | --- | --- |
| route | `transport/route.hpp` | `src/net-transport-01.cpp` |
| condenser | `transport/condenser.hpp` | `src/net-transport-02.cpp` |
| receive | `transport/receive.hpp` | `src/net-transport-03.cpp` |
| session | `transport/session.hpp` | `src/net-transport-04.cpp` |
| compress | `transport/compress.hpp` | `src/net-transport-05.cpp` |
| packets | `transport/packets.hpp` | `src/net-transport-06.cpp` |

`not_implemented` prints `not implemented:` and a name, then ends the program.

`kingdoms-netgame-transport` prints those names and checks that the call ends the program.
