# Kingdoms network records

Target `oa-kingdoms-netgame-records`, header
`oa/kingdoms/netgame/records.hpp`, namespace
`oa::kingdoms::netgame::records`.

The library builds and reads records for a Kingdoms network match. Its eleven
units have thirteen routines that are named and have no body yet.
`not_implemented_routines()` lists them. Calling `not_implemented` prints `not implemented:`
and the routine name, then ends the program.

`kingdoms_record_layout()` publishes the lengths and phases. The module test
checks those numbers against the literal arrays in the test. Types
`0x02` through `0x2e` are records. Types `0x2c` through `0x2e` store a prefix
in that table; the length on the wire is the `u16` at +1. A phase of 0 is
never sent, 1 is loading, 2 is play, and 3 is both. The byte is stored as
published.

The following differences affect outgoing records:

- The shared bit writer packs the low bits first. When a field fills the last
  word, even exactly, Kingdoms doubles the word count and keeps the old words.
  The shared writer reports overflow at that point. Both `net_grow_bit_writer`
  and `net_write_bits` remain pending.

## Directed records

`directed_records.hpp` declares the guaranteed team byte and the chat sender
for a selection of seats. A changed nonzero team byte moves the sender's
unit sight to the recipient and marks explored cells. Zero returns sight
to the sender without painting it. The seat's unit range includes both ends.
Chat visits the selected seats in order, reports the line in network missions
and posts it locally even when no seat qualifies.

`kingdoms-netgame-records-directed` checks delivery, sight, chat and the
shared send rate calculation. Shared transport uses fixed storage and
schedules from the current tick. Kingdoms needs growing packet pools,
buffer retention and a deadline advanced from the previous deadline,
falling back to half an interval from now when behind. These queue
operations remain pending.

## Directory searches

`kingdoms-netgame-records-directories` checks the shared asset store's
wildcards, counts, file names and recursive paths. A count skips only
`.` and `..`. Its directory flag selects folders alone. A file list keeps
names such as `.hidden`. The search can include loose files even with an
active key.

Three named operations remain pending. `net_walk_directory` needs a fresh
merged listing in each subfolder. The shared recursive scan stays with the
source of the folder. `net_sort_two_name_lists` and `net_compare_file_times`
need the paired sort and the listing with decimal sizes, which are still
in the Total Annihilation campaign library.

## Session traffic

`session_records.hpp` declares the senders, receivers and `net_dispatch_records`.
A `Session` uses the match's seats, resolved setup blocks, unit environment,
network session and reusable packet buffer. The match supplies the clock,
transport, lobby, script and presentation calls. A missing service stops at
the call and names it. A local colour reply triggers a setup update.

The shared match library supplies seat lookup, host selection, record admission
and the fields of script starts, builder links, rejections and departures.
Kingdoms uses type 0x0e for the 22-byte script start. A ping advances its stamp
by one interval even after a long delay. Chat keeps the previous buffer bytes
after the terminating zero.

`kingdoms-netgame-records-session` checks outgoing bytes, dispatch order,
changes to seats and units, clock wrap, and malformed lengths.
`kingdoms-netgame-records-map-tiles` checks the layout, the pending names,
and diagnostics for a missing seat or pool. It also
checks bit packing and the capacity limit. The feature simulation broadcasts
burn and reclaim actions through the shared six-byte feature event (type
0x0c). The test checks the sending seat, wire bytes and local map changes,
including when the match sends no event.

## Player setup and ground paths

`net_send_player_setup` compares a checksum of each local or computer
seat's 156-byte setup with the last value sent to each mirrored seat.
Each receiving seat remembers one value per sender. A changed
block goes out as type 0x1e. Before play, `net_exchange_machine_group`
asks the host for missing groups with type 0x1f. The first host mark
determines the destination id, even if a free seat has that mark.

`net_pack_path_state` appends the blocked bit, optional squad speed,
up to three waypoints and an optional stopping heading. The caller
supplies the map's coordinate widths and storage for the shared bit
writer. A full stream reports overflow in the writer.

`kingdoms-netgame-records-setup` checks the seat searches, packet bytes,
delivery order, per-peer checksums, waypoint boundaries and motion flags.

## Player status

`status_records.hpp` pairs a `RecordSession` with the ten seat setups in
slot order. The match supplies the guaranteed directed send, the shared
counter and the mission controller. The match walks ten seats, but each
seat has eleven placement marks per array so a sender can still use its
creation index of 10. The first placement updates the seat.
Each flagged placement draws an acknowledgement from every eligible local
seat. An unfinished match can also send a placement back. A handshake
waits 250 ms even when complete. A blocked recipient can keep it pending
without receiving a packet.

`kingdoms-netgame-records-status` checks placement bytes and marks, mana
transfers, counter wrap, host selection, the shared colour records and
send intervals. Applying the interval to the send queue is pending.
The shared calculation gives the interval but leaves all eleven channels
unchanged. A new rate must leave a disabled queue off.

## Delivery and loading

`delivery.hpp` exposes `RecordSession` for a match. The shared match rules
resolve player ids, local senders and the host over the ten seats. The
lobby supplies the player setup records. The transport supplies the
directed send, queue and session close operations. A missing required
operation ends the match.
Broadcasts use the current delivery setting. A temporary change flushes
queued traffic on both sides of the send. A relay addresses each remote
group once, except that group ten never suppresses a later send.

`net_send_loaded_and_roster` keeps the host's start assignments across
retries. Guests announce loading while waiting for the other seats. The
host waits for both load and roster acknowledgements. The match supplies
the relay setting and the start roster separately from the seat records.
The shared transport handles table lookups. Handler registration, the
initial ping timestamp and receive buffer allocation in
`net_init_packet_field_table` remain pending.

`kingdoms-netgame-records-delivery` checks delivery modes and traffic
counters, the loading barrier, message expiry, buffer release, unit names,
movement, conversion and flying goals. The name store has one slot per
unit. Sliding goals use the orders system's seek stream, including
the optional heading. A missing goal slot leaves the motion bits next in
the stream.

## Unit catalogues and state

During loading, `net_send_unit_name_list` broadcasts up to eight names at a time.
`net_accept_unit_name_list` accumulates distinct names for each seat and
replies with a checksum. Acknowledging a checksum and finishing a list are
separate steps. `net_match_watcher_names` keeps the local catalogue order
and spelling for names present at every participating seat. The caller
provides a name store per seat, the filtered catalogue and a loading wait.

During play, `net_send_unit_state` visits a sixth of a seat's candidates,
rounded up. The 96-byte threshold applies after a movement update. The
terminator and rotating full unit follow even at the threshold. The shared
bit writer uses bounded storage. The match supplies navigator operations
and the veteran level. `kingdoms-netgame-records-unit-records` checks both
protocols, including retries, malformed names, movement and attached units.

## Transfers and traffic

`transfer_records.hpp` holds the ten loading transfers, seat commands, pause
and rejection controls, and the traffic display. The match supplies directed
delivery, file access within the game folders and a maximum file size.
Requests carry a terminated name. Data packets always occupy 522 bytes,
including the last packet. A receiver uses the first total and writes the
file only on an exact match. A rejection ends loading.

`kingdoms-netgame-records-transfers` exercises these operations and the
shared bit streams and traffic counters. The display samples every 30
ticks and uses the received count for both packet rates.
