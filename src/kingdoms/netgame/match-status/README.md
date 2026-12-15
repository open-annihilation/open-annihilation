# Seat status in a Kingdoms network match

The local finish wait, the per-tick seat advance, and the speed and stall numbers a match keeps.

Target `oa-kingdoms-netgame-match-status`, header `oa/kingdoms/netgame/match_status.hpp`, namespace `oa::kingdoms::netgame::match_status`.

`net_mark_respawn_wait` and `net_clear_respawn_wait` show the local victory or defeat panel and set a deadline 90 display ticks ahead. Clearing can also remove a remote seat's units. `net_check_finish_clock` sets the local loss flag strictly after a positive deadline.

`net_tick_player_status` advances the match's path search and active seats. Each seat has its own 30-tick deadline. The viewing seat updates radar and sends its placement every fourth network update. Local and computer seats divide one percent of the mogrium above half capacity among the other seats they share with. The amount rounds to float once, before the first transfer.

Keep one `StatusState` per match. Supply the search named by `KingdomsGame::ai_search`, the seat pictures, the simulation services and the result and radar hooks. A missing required call ends the program and names the call. The player owner must store the defeat byte after the unit sweep.

`speed_low`, `speed_high` and `network_speed_floor` are the speed limits. `stall_grace_seconds` is the added seconds.

`not_implemented_routines()` lists the outstanding speed, timeout, radar, unit-state and session operations. The session update still needs a longer local name and four replacement user words.

`kingdoms-netgame-match-status` checks the deadline, panel and removal order, path budgets, phase samples, seat changes, radar and send sequence, and the exact amounts shared. It also checks the speed and timeout values and the differences in session updates.
