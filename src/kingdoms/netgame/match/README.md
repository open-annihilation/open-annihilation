# A Kingdoms network match once play has started

A Kingdoms network match once play has started. The library is registered. The match's sending,
receiving and applying of unit states runs in the application (`src/kingdoms/app`), through the
records and match-status modules; this library holds no behaviour yet.

Target `oa-kingdoms-netgame-match`, header `oa/kingdoms/netgame/match.hpp`, namespace `oa::kingdoms::netgame::match`.

`module_present` reports that the library is linked. The test `kingdoms-netgame-match` checks that.

## The recorded games through the receive path

`kingdoms-netgame-match-streams-data` plays every unit-state record of the recorded games of the
original (`OA_KINGDOMS_CORPUS_DIR`: the ten captures and the two sent streams of relay game
`513a65dedcef72`) through `net_apply_unit_state`, the routine the match's receive path runs. It
needs the Kingdoms installation (`OA_KINGDOMS_GAME_DIR`):

- each stream's unit names go through the catalogue reader, and each type takes the installed unit
  file of that name, so the speed byte is read and written at the unit's own maximum velocity;
- the map the stream's room chose gives the coordinate widths, and every movement record of a unit
  the receiver does not hold is read by `net_read_discarded_unit_delta`;
- every full unit is read by `sim_apply_full_unit_state`, ends inside the record's last byte, and
  is written again by `net_write_unit_full_state` to the recorded bits, carried units and build
  fractions included.

It pins the counts the recordings hold. The recordings carry no flier's movement record, so the
flier path is not walked.
