# Match records

Seat lookups, record admission and eight record bodies, shared by both
games. Target `oa-netgame-match-records`, namespace
`oa::netgame::match_records`. Header only. It links the shared transport
and the [simulation match records](../../sim/match-records/README.md).
The seat selection functions and feature event are available through both
targets. This target adds wire encoding and record admission.

## Entry points

`oa/netgame/match_records/seats.hpp`:

- `SeatRules` is the caller's status bytes and the id that names no seat.
- `seat_id` reads one slot. A slot past the seats, or a free seat, answers
  with the absent id.
- `seat_index_of` returns the lowest seat that answers to an id. The absent
  id never matches. No match returns the seat count.
- `seat_of_id` returns that seat, or null.
- `first_id_with_status` returns the id of the first seat with one status.
  It does not read whether the seat is occupied.
- `simulated_here` is true for an occupied seat whose status is the human
  status or the computer status.
- `first_machine_player_id` returns the id of the first seat `simulated_here`
  accepts.
- `free_seat_index` returns the first seat that is not occupied and not
  closed.
- `host_seat_index` returns the first seat whose setup block carries the
  caller's host mark. Occupied is the caller's access, so an access that
  answers occupied for every seat counts a seat whose occupied word is
  clear. The mark is the caller's mask against the mark byte: one bit, or
  the whole byte when the mask is 0xff. The caller resolves the setup
  block. A missing block is skipped.
- `highest_id_seat_index` returns the occupied seat with the highest id
  whose status is one of the caller's two, or the seat count when there is
  none. Equal ids keep the earlier seat. The caller applies the host mark.

`oa/netgame/match_records/admission.hpp`:

- `narrow_record_admitted` is true when the caller's layout accepts the type
  and the type's phase byte shares a bit with the current phase. A null
  layout is the transport's null layout.

`oa/netgame/match_records/shaped.hpp`:

- `FeatureEvent`, `CobStart`, `BuilderLink`, `PlayerValueRequest`,
  `PlayerValueReply`, `Reject`, `DisconnectNotice` and `MachineGroupRequest`
  are the eight bodies. The type byte is the template argument.
- `visit_fields` walks one body's fields in wire order, after the type byte.
- `detail::FieldReader` and `detail::FieldWriter` are the one reader and
  the one writer. The writer stops at the length the encode sets.
- `encode_shaped` writes a type byte and the fields the caller visits. The
  length is the caller's. The fields must fill that length exactly.
- `decode_shaped` reads a record of that length whose first byte is the
  type. It refuses a null pointer, a size that is not the length, and a
  different type byte.

`oa/netgame/match_records/score_report.hpp`:

- `dispatch_listed_launch` sends the host's settings, then each listed player
  in order, and starts the score countdown. Guests do none of these.
- `score_seat_listed` is true when the seat is occupied or it has built units.
- `score_dispatch` sends an interval from the host and the final report from
  the local winner. A closed session sends nothing. The final report is the
  last one.
- `dispatch_score_seats` sends each listed seat that decision names.
- `dispatch_listed_scores` is that send when the count is already the listed seats.
  Both games call it.
- `truncated_low32` keeps the low 32 bits of a total converted toward zero.
  A value outside the 64-bit range, and a non-number, gives 0.

The caller supplies an access type with static `id`, `status` and `in_use`,
and for a host lookup a `mark` of the setup block. The seat count is the
span's size.

## State

The module keeps nothing. It reads the seats, the setup blocks, the layout
and the record bytes the caller passes, and it writes only the buffer
`encode_shaped` is given and the record `decode_shaped` is given.

## Invariants

A free seat answers to no id. The absent id never selects a seat. The first
match wins, in slot order. Occupied is whatever the caller's access
reports. `simulated_here`, `free_seat_index`, `host_seat_index` and
`highest_id_seat_index` all use that access, so an access that answers
occupied for every seat can name an empty seat as the host. The host mark
is the caller's mask against the setup block's mark byte. `encode_shaped`
writes the type byte, then the fields, little-endian, and refuses a length
the fields do not fill. `decode_shaped` reads those fields back. Neither
reads a length table.

## Tests

`net-match-record-shape` runs the lookups on five seats whose id sits after
the occupied word and whose status bytes are not a ten-seat game's. It
admits a type whose phase and length are not that game's, encodes a feature
event under another type byte plus a record whose fields are stored in a
different order from the order they are written, and decodes that record
back, including each refusal. An access that answers occupied for every
seat makes an empty seat the host and the highest-id seat. `net-match-shared-callers`
checks the ten-seat wrappers, the host id, the host designation, and which
narrow records the pump admits.

## Limitations

The eight bodies are the ones whose fields are the same for both games. A
body that differs stays with the game that owns it. Admission does not
decide a wide record or a route batch. The host designation returns a slot;
the caller writes the mark.
