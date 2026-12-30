# Seat status in a Kingdoms network match

The local finish wait, the per-tick seat advance, and the speed and stall numbers a match keeps.

Target `oa-kingdoms-netgame-match-status`, header `oa/kingdoms/netgame/match_status.hpp`, namespace `oa::kingdoms::netgame::match_status`.

`net_mark_respawn_wait` and `net_clear_respawn_wait` show the local victory or defeat panel and set a deadline 90 display ticks ahead. Clearing can also remove a remote seat's units. `net_check_finish_clock` sets the local loss flag strictly after a positive deadline.

`net_tick_player_status` advances the match's path search and active seats. Each seat has its own 30-tick deadline. The viewing seat updates radar and sends its placement every fourth network update. Local and computer seats divide one percent of the mogrium above half capacity among the other seats they share with. The amount rounds to float once, before the first transfer.

`net_apply_unit_state` shares the movement list and rotating slot walk with replication. Supply the sender's window and `UnitStreamHooks` for the live and discarded paths, motion, height and the final update. A stale entry consumes its movement bits without replacing the unit. An out-of-range index or definition still advances the sender's units and suppresses the final update. `kingdoms-netgame-unit-stream` checks the order and slot choices.

A running match belongs to the application (`src/kingdoms/app/src`): `lan.cpp` receives the records and applies the unit states, `match_owner_stream.cpp` sends this machine's units, and `match_playback.cpp` applies those of a recorded game. They use this library and [records](../records/README.md).

Keep one `StatusState` per match. Supply the search named by `KingdomsGame::ai_search`, the seat pictures, the simulation services and the result and radar hooks. A missing required call ends the program and names the call. `store_defeat` runs after the unit sweep and must keep the defeat byte.

A match gets the timeout scan from [control](../control/README.md) and the change of the session's name and user words from [session](../session/README.md). The speed change, `net_send_speed`, is in [records](../records/README.md).

`kingdoms-netgame-match-status` checks the deadline, panel and removal order, path budgets, phase samples, seat changes, radar and send sequence, and the exact amounts shared. It also checks the speed and timeout values and the differences in session updates.

`kingdoms-netgame-match-capture` compares this library with the game's own messages. It reads the recorded games of two seats, played without a break, in the folder `OA_KINGDOMS_CORPUS_DIR` names, and leaves out those its `kOtherMatches` lists: rooms of three, a match that ends, one stopped early, and one paused and played at every speed. Each placement record is applied and sent again, and each idle unit update is sent again by `net_send_unit_state`. The bytes must be the same, and the seat advance must send placement on the same ticks. When the folder also holds the two sent streams of a longer battle, the test reads those too: placement replies and speed changes go through their handlers and back out as the same bytes, and idle unit updates are sent again.

Other tests cover the rest of a match:

- `kingdoms-ui-multiplayer-capture` checks the load barrier. It applies each loaded record through the loaded gate, compares every load-state record the room sends with the game's own, and checks which records follow a seat's last loaded record.
- `kingdoms-netgame-match-streams-data` reads the unit updates that carry movement ([below](#reading-the-unit-states-of-whole-games)).
- `kingdoms-netgame-records-codec` sends every aim and fire record again as the same bytes, and applies every unit-name list.
- `kingdoms-app-lan-control-data` checks stall messages and rejections sent during play.
- `native-kingdoms-lan-match` runs two copies of the game against each other and compares their units at the end of the match.

These sends are not compared with the game's own messages. The records tests check them against stored cases only:

- the opening spawn and build-completion records (`net_send_unit_spawn`, `net_send_build_complete`)
- unit updates that carry movement
- pings during play
- the unit-name lists (`net_send_unit_name_list`)

## Reading the unit states of whole games

`kingdoms-netgame-match-streams-data` plays every unit-state record of five recorded games of two
players and of one longer battle through `net_apply_unit_state`, the routine a match's receive path
runs. The folder `OA_KINGDOMS_CORPUS_DIR` names must hold them: the packet captures of both
machines for each game, and the two sent streams of the battle. The test also needs the Kingdoms
installation (`OA_KINGDOMS_GAME_DIR`):

- each stream's unit names go through the catalogue reader, and each type takes the installed unit
  file of that name, so the speed byte is read and written at the unit's own maximum velocity;
- the map the stream's room chose gives the coordinate widths, and every movement record of a unit
  the receiver does not hold is read by `net_read_discarded_unit_delta`;
- every full unit is read by `sim_apply_full_unit_state`, ends inside the record's last byte, and
  is written again by `net_write_unit_full_state` to the same bits, carried units and build
  fractions included.

It also checks how many records of each kind the games hold. None of them holds a flier's movement
record, so the flier path is not checked here.

## Skipped paths and match reports

`net_read_discarded_unit_delta` consumes a ground path without moving a unit. Give it the two map coordinate widths and check the reader for overrun before reading another unit. It keeps repeated points and leaves the unused points and the last two words alone.

`net_submit_chat_report` refreshes the tables before checking chat delivery again. Online delivery uses the local player's network id, then the reporting library receives the current local player. The score reporter supplies the fill and library calls. The match owner supplies the launch state and chat upload. Required hooks must be set. The library timer runs even for an offline launch. Online matches submit the interval event when the countdown reaches zero.

`kingdoms-netgame-match-status-reports` checks the path and cursor, and changes to chat routes and the local seat during delivery.
