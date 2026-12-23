# Seat status in a Kingdoms network match

The local finish wait, the per-tick seat advance, and the speed and stall numbers a match keeps.

Target `oa-kingdoms-netgame-match-status`, header `oa/kingdoms/netgame/match_status.hpp`, namespace `oa::kingdoms::netgame::match_status`.

`net_mark_respawn_wait` and `net_clear_respawn_wait` show the local victory or defeat panel and set a deadline 90 display ticks ahead. Clearing can also remove a remote seat's units. `net_check_finish_clock` sets the local loss flag strictly after a positive deadline.

`net_tick_player_status` advances the match's path search and active seats. Each seat has its own 30-tick deadline. The viewing seat updates radar and sends its placement every fourth network update. Local and computer seats divide one percent of the mogrium above half capacity among the other seats they share with. The amount rounds to float once, before the first transfer.

`net_apply_unit_state` shares the movement list and rotating slot walk with replication. Supply the sender's window and `UnitStreamHooks` for the live and discarded paths, motion, height and the final update. A stale entry consumes its movement bits without replacing the unit. An out-of-range index or definition still advances the sender's units and suppresses the final update. `kingdoms-netgame-unit-stream` checks the order and slot choices.

Keep one `StatusState` per match. Supply the search named by `KingdomsGame::ai_search`, the seat pictures, the simulation services and the result and radar hooks. A missing required call ends the program and names the call. The player owner must store the defeat byte after the unit sweep.

`speed_low`, `speed_high` and `network_speed_floor` are the speed limits. `stall_grace_seconds` is the added seconds.

`not_implemented_routines()` lists the outstanding timeout, radar and session operations. The speed change, `net_send_speed`, is in the records library. The session update still needs a longer local name and four replacement user words.

`kingdoms-netgame-match-status` checks the deadline, panel and removal order, path budgets, phase samples, seat changes, radar and send sequence, and the exact amounts shared. It also checks the speed and timeout values and the differences in session updates.

`kingdoms-netgame-match-capture` reads the recorded games of two seats played without a break, and leaves out those its `kOtherMatches` names: rooms of three, a match that ends, one stopped early and one paused and played at every speed. Each placement record is applied and sent again, and each idle unit update is broadcast again by `net_send_unit_state`, and both must match the capture. The seat advance must send placement on the same ticks the captures record. The captures it reads have two seats, idle units, and no speed, stall or placement-reply records.

The load barrier is already checked by `kingdoms-ui-multiplayer-capture`. `play_host` and `play_guest` apply each loaded record through the loaded gate in the host and joiner order the captures show, and `drive_side` compares every load-state record, including the opening one, with the capture. Its `check_start` reads the host's and first guest's capture of every scene but the three `other_starts` names (two rooms of three, and a map download during which the host goes on sending roster records) and checks the order the captures show: after a seat's last loaded record, the next records from that seat are a ping, a spawn, a build completion, a load state or a unit-name record, and the first unit update is tick 1. That step checks the captures, not the engine. The engine's tick 1 idle update is compared above. The opening spawn and build-completion records stay owed: `net_send_unit_spawn` and `net_send_build_complete` are not yet compared with a capture.

The match pump (K7.6) has not landed, so match-phase behaviour cannot be verified against play. Until it lands, these stay owed: stalls sent during play, sending unit updates that carry movement, combat records (the relay game has them; `net_send_aim` and `net_send_fire` are not yet compared with it), in-play pings, the unit-name catalogue driven through a capture, a two-process digest of the first tick, and the load-screen tail steps that need the play state.

The relay game's two sent streams are in the recordings directory. `513a65dedcef72-steve-out.rec.zst` and `513a65dedcef72-second-out.rec.zst` are read with `parse_cgr1`. Placement replies go through the status handler and back out as the same three bytes. The speed records on the second stream go through the speed handler and `net_send_speed`. Idle unit updates are broadcast again by `net_send_unit_state`. Unit updates that carry movement are read back through `net_apply_unit_state`, at the map's coordinate widths and each unit's own maximum velocity, by `kingdoms-netgame-match-streams-data` ([the match module](../match/README.md)); sending them is still owed.

## Skipped paths, radar and match reports

`net_read_discarded_unit_delta` consumes a ground path without moving a unit. Give it the two map coordinate widths and check the reader for overrun before reading another unit. It keeps repeated points and leaves the unused points and the last two words alone. `net_mark_radar_unit` passes one unit to the radar owner's pending draw marker.

`net_alloc_report_tables` prepares a match's fixed `ReportTables`. Supply the setting directory, numeric array and map name references and register each block with the match's storage owner. Keep the tables in place while registered. A failed reservation shuts reporting down. The map has its own text buffer and the last setting has no name.

`net_submit_chat_report` refreshes the tables before checking chat delivery again. Online delivery uses the local player's network id, then the reporting library receives the current local player. The score reporter supplies the fill and library calls. The match owner supplies the launch state and chat upload. Required hooks must be set. The library timer runs even for an offline launch. Online matches submit the interval event when the countdown reaches zero.

`kingdoms-netgame-match-status-reports` checks the path and cursor, radar callback, table links and allocation failures, and changes to chat routes and the local seat during delivery.
