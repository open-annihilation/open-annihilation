# Kingdoms network records

The network session embedded in the match, the player-setup bytes a seat
points at, the unit-name exchange, and the send queue. These records belong
to Kingdoms. They are separate from the records in `src/totala/core`. This module
includes the Kingdoms match records and does not include the other game.
The tests include both games' headers and link both.

`net.h` compiles as C11 and as C++20. In C++ the types live in
`namespace oa::kingdoms`. The struct tags carry a Kingdoms prefix, so one
program can include both games' records. `net.hpp` includes `net.h`.
Target `oa-kingdoms-core-net` is header-only.

The session slice and the seat are `KingdomsGame` and `KingdomsPlayer`.
This header pins their network fields and does not declare a second copy.
`KingdomsGame.session` is the byte block `KingdomsNetSession` lays out.
`KingdomsNetPlayerSetup` is the same span as `KingdomsPlayerInfo`: it names
the role and the colour index, and its flag byte is `KingdomsPlayerInfo.flags_hi`.

| Record | Size |
|---|---|
| `KingdomsNetSession` | `0x58c`, the match's session block |
| `KingdomsNetPlayerSetup` | `0x9c`, the copied player-setup span |
| `KingdomsCarryRecord` | 7 bytes, with child and parent slots in little-endian order |
| `KingdomsUnitList` | `0xc0` |
| `KingdomsSendQueue` | `0xb53c` |
| `KingdomsNetChannel` | `0x1044`, eleven inline |
| `KingdomsSendBuffer` | `0x43e` |
| `KingdomsNetPacket` | `0x20` |
| `KingdomsFrameReceiver` | `0x23c`, embedded in the send queue |
| `KingdomsPlayerFrame` | `0x34`, ten inline |
| `KingdomsRecordQueue` | `0x1c`, embedded in the player frame |
| `KingdomsRecordRing` | `0x180c` |

Every record is packed. Each record's size and each field's offset are
pinned. A seat's `clock_delta` is the local clock times
`OA_KINGDOMS_NET_CLOCK_SCALE`, minus the other machine's clock, in
milliseconds. `ping_stamp` advances by `OA_KINGDOMS_NET_PING_STEP`.

Unit, motion, owner and type fields that a network record reads live on
those records. They are not declared here. The name-row stride and the
enumerated-session stride are named constants; those rows are not records
of this module.

Tests `kingdoms-core-net-c` and `kingdoms-core-net-cpp` include both games'
core headers and check the sizes and a handful of field bytes.
