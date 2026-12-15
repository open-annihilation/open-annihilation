# Kingdoms network records

Target `oa-kingdoms-netgame-records`, header
`oa/kingdoms/netgame/records.hpp`, namespace
`oa::kingdoms::netgame::records`.

The library is the records a Kingdoms network match sends. Nine units, one
source each. Sixteen routines are named and have no body yet.
`not_implemented_routines()` lists them. Calling `not_implemented`, or one of
the two pending routines with signatures, prints `not implemented:`
and the routine name, then ends the program.

`kingdoms_record_layout()` publishes the lengths and phases. The module test
checks those numbers against the literal arrays in the test. Types
`0x02` through `0x2e` are records. Types `0x2c` through `0x2e` store a prefix
in that table; the length on the wire is the `u16` at +1. A phase of 0 is
never sent, 1 is loading, 2 is play, and 3 is both. The byte is stored as
published.

The code named below sits in the other game's network module, a Total
Annihilation tier. A Kingdoms library cannot call it until that code moves to
a shared tier and takes these records as a parameter, so none of it is
declared here:

- The bit writer packs bits the same way. It reports overflow instead of
  doubling its word buffer. The unit-state routines need that doubling.
- The other game's unit-state writer stops at 512 bytes. Kingdoms' writer
  stops at 96, writes mana in 4 bits, and adds motion words, so those two
  routines stay on the pending list.
- The send queue and its pacing already use the pinned channel count, payload,
  ring, and pool sizes. The other game's send queue does not grow. The growth
  counts are already on the Kingdoms net record.

## Session traffic

`session_records.hpp` declares the senders, receivers and `net_dispatch_records`.
A `Session` uses the match's seats, resolved setup blocks, unit environment,
network session and reusable packet buffer. The match supplies the clock,
transport, lobby, script and presentation calls. A missing service stops at
the call and names it. The local colour reply still needs the setup sender.

The shared match library supplies seat lookup, host selection, record admission
and the fields of script starts, builder links, rejections and departures.
Kingdoms uses type 0x0e for the 22-byte script start. A ping advances its stamp
by one interval even after a long delay. Chat keeps the previous buffer bytes
after the terminating zero.

`kingdoms-netgame-records-session` checks outgoing bytes, dispatch order,
changes to seats and units, clock wrap, and malformed lengths.
`kingdoms-netgame-records-map-tiles` checks the layout, the pending names,
the two pending calls and diagnostics for a missing seat or pool. The remaining
tests print their unit's names.
