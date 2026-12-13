# Seat status in a Kingdoms network match

The local finish wait, the per-tick seat advance, and the speed and stall numbers a match keeps.

Target `oa-kingdoms-netgame-match-status`, header `oa/kingdoms/netgame/match_status.hpp`, namespace `oa::kingdoms::netgame::match_status`.

The module declares three routines with no body, leaves one unnamed routine undeclared, and publishes the speed limits and the added seconds of a Kingdoms match.

The three routines are `net_mark_respawn_wait`, `net_clear_respawn_wait` and `net_tick_player_status`, in `status.hpp` and `src/net-match-01.cpp`. A call prints `not implemented:` and the routine name, then ends the program. `not_implemented_routines()` returns the three names.

`speed_low`, `speed_high` and `network_speed_floor` are the speed limits. `stall_grace_seconds` is the added seconds.

`kingdoms-netgame-match-status` prints those names, checks that list and the four values, and checks that calling each declared routine ends the program and names it.
