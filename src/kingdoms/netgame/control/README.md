# Timing and failure in a Kingdoms network match

Stall scanning and reason-6 rejection, seat cleanup and host handover on
departure, session notices for 0x23 integrity and 0x1A disconnect records, and
file-store bindings for 0x2E map transfers during loading.

Target `oa-kingdoms-netgame-control`, header `oa/kingdoms/netgame/control.hpp`,
namespace `oa::kingdoms::netgame::control`.

## Contents

- `net_drop_stalled_player` formats the rejection countdown line
  (`"%s will be rejected in %d seconds"`) for a silent remote seat using
  `multi_timeout_secs - signed(now - clock_sample) / 30 + 20`, broadcasts
  rejection reason 6 when the remainder drops below 1, and marks the reject
  dialogue closed.
- `net_drop_player` clears a departing seat's team, sweeps its units, updates
  the player count and alliance row, submits a network match report, and hands
  the host mark to the remaining human seat with the highest DirectPlay id when
  the host leaves during play.
- `format_session_notice` formats the localized notice for record 0x23
  (`"<name> has modified his executable.  Game integrity breached."`, posted
  twelve times on channel 8 by the record dispatcher) and record 0x1A
  (`"Player <name> has disconnected"`).
- `poll_stall_timeout` connects `ui_open_reject_on_timeout` and
  `net_drop_stalled_player` over the match UI's real `RejectPlayer` window and
  translation table (`StallUiHooks`).
- `MapTransferStore` and `bind_map_transfer` bind `TransferSession` to the
  installed archives and a download directory for 0x2E map transfers. The
  store serves the one file named with `offer`, and no transfer is larger than
  `max_transfer_file_bytes`.

The battle room of the app module calls these: a live match scans once for a
silent player after each frame's records, with the timeout and the permission
to drop a player from the game options.

The test `kingdoms-netgame-control`
checks `net_drop_stalled_player` and `net_drop_player` against stored cases,
the notices, and the bindings for the stall timeout and map transfers.
