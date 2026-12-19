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

## Skipped paths, radar and match reports

`net_read_discarded_unit_delta` consumes a ground path without moving a unit. Give it the two map coordinate widths and check the reader for overrun before reading another unit. It keeps repeated points and leaves the unused points and the last two words alone. `net_mark_radar_unit` passes one unit to the radar owner's pending draw marker.

`net_alloc_report_tables` prepares a match's fixed `ReportTables`. Supply the setting directory, numeric array and map name references and register each block with the match's storage owner. Keep the tables in place while registered. A failed reservation shuts reporting down. The map has its own text buffer and the last setting has no name.

`net_submit_chat_report` refreshes the tables before checking chat delivery again. Online delivery uses the local player's network id, then the reporting library receives the current local player. The score reporter supplies the fill and library calls. The match owner supplies the launch state and chat upload. Required hooks must be set. The library timer runs even for an offline launch. Online matches submit the interval event when the countdown reaches zero.

`kingdoms-netgame-match-status-reports` checks the path and cursor, radar callback, table links and allocation failures, and changes to chat routes and the local seat during delivery.
