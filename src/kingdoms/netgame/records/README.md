# Kingdoms network records

Target `oa-kingdoms-netgame-records`, header
`oa/kingdoms/netgame/records.hpp`, namespace
`oa::kingdoms::netgame::records`.

The library is the records a Kingdoms network match sends. Nine units, one
source each. Twenty-six routines are named and have no body yet.
`not_implemented_routines()` lists them. Calling `not_implemented`, or one of
the three routines that already have a signature, prints `not implemented:`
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
  routines stay among the twenty-six.
- The send queue and its pacing already use the pinned channel count, payload,
  ring, and pool sizes. The other game's send queue does not grow. The growth
  counts are already on the Kingdoms net record.
- Seat lookup, the free seat, and the host id already exist. They read
  `Player`. Kingdoms seats are `KingdomsPlayer`, and the host flag is
  `KingdomsPlayerInfo.host`. A match change supplies that seat.
- The 22-byte script-call pack matches the other game's script-start record
  except the type byte is `0x0e`. The length of `0x0e` is in the layout. That
  record's type is `0x10`, which is Kingdoms' 4-byte fire record.

`kingdoms-netgame-records-map-tiles` prints the twenty-six names, checks
the layout, and checks that calling a declared routine ends the program and
names it. The other eight tests print that unit's names.
