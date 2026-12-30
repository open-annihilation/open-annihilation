# Kingdoms network transport

Target `oa-kingdoms-netgame-transport`, header `oa/kingdoms/netgame/transport.hpp`, namespace `oa::kingdoms::netgame::transport`.

The condenser uses the shared network transport for staging, compression,
delivery, retries and the join block size. Guaranteed sends bypass simulated
loss. The packet pump reads direct traffic through the session. For framed
traffic the caller supplies the record receiver, which counts its own datagrams.
The owner reserves packet storage and the pump grows the capacity within it.

The condenser starts each LZ77 stream with a fresh 4096-byte window.
`kingdoms-netgame-transport-05` checks the shared SQSH codec's match choices,
flag groups, trailing byte and window wrap. The decoder also accepts an
initial dictionary. The encoder only supports a fresh window.

The shared stage reserves three bytes for the
header and refuses payloads above 2797 bytes. The shared decoder rejects
empty datagrams and bodies too large for its storage.

`kingdoms-netgame-transport-06` checks the shown traffic rates and the shared
condenser's storage.

The join word starts at 17. The send path stages one frame and retains the
destination after sending. The receive path uses the ten playable seats to
reclaim slots and the Kingdoms record lengths to split frames. A fresh frame
spreads records from the previous frame tick. A busy ring brings its records
due immediately and leaves the new frame for retry.

A room keeps one ring for each other player. It stamps and takes records on
the scaled display clock, so before that clock is bound they are due at once.
`kingdoms-app-lan-control-data` checks the ticks in which one datagram's updates
reach a match.

`kingdoms-netgame-transport-03` checks the join word, sends, seat lookup,
record sizes, tick spacing, wraparound and queue limits. The shared storage
has no retained send pool or separate allocation and release of receive
buffers. Rebinding a slot clears its ring. This library does not deliver
the frames a ring puts aside; the application's room takes frames from the
rings and keeps its own waiting frame.

The session uses `oa::netgame::session` and its in-memory or socket backend.
`kingdoms-netgame-transport-04` exercises the shared calls with the Kingdoms
application identity, session flags and join data. It checks the sender,
recipient and delivery mode on the wire, receive retries, player changes
and leaving a game. The shared session keeps a boolean delivery setting
and up to 16 characters of the game name. It does not expose provider
handles, formatted error descriptions or a player address buffer.

`kingdoms-netgame-transport-corpus` reads every packet capture in the folder
`OA_KINGDOMS_CORPUS_DIR` names, and skips when that is unset. Resealing a
datagram gives the same bytes, and so does sending a stored datagram again. A
compressed datagram sent again has the same bytes, or differs in the last one
only. That byte is the unused literal slot after the end marker. It lies in
the clear tail the checksum does not cover, and no receiver reads it. The
engine sends zero there when no earlier literal of the frame filled the slot;
the game can send another value.

The test also compares the module with itself: `net_decode_condenser_frame`
with `unwrap_frame`, the split records with that opened frame, and a datagram
sent again, once opened, with the same frame. The two sent streams of a whole
battle go through the same receive path when the folder holds them. Without
them the test says that this check was not made.

Two units have a header, a source and a test. The other tests cover shared
calls with the Kingdoms rules.

| Unit | Header | Source |
| --- | --- | --- |
| condenser | `transport/condenser.hpp` | `src/condenser.cpp` |
| receive | `transport/receive.hpp` | `src/receive.cpp` |

`not_implemented` prints `not implemented:` and a name, then ends the program.

`kingdoms-netgame-transport` checks that the call ends the program.
