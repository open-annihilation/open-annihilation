# Match records used during simulation

The header-only target `oa::sim::match_records` exposes
`oa/sim/match_records.hpp`. Both games supply their seat records, status
values and player-info lookup. The helpers identify a seat, the first
locally simulated player and the host. A feature change contains an action
and two cell coordinates. Its template argument supplies the message type.

`oa::netgame::match_records` exposes the same types and functions and owns
the wire reader and writer. The `net-match-record-shape` test checks the
shared operations with a different seat layout. The Kingdoms feature tests
exercise them with live game records.

A full unit update's build byte is decoded by `build_fraction`: the byte
times the float 1/255, rounded once to float. `build_fraction_differs` says
whether it changes the stored fraction, compared in double precision, so a
byte whose product a float cannot hold always differs. Its `StoredNan`
argument says what a stored fraction that is not a number does: Total
Annihilation replaces it, Kingdoms keeps it.
