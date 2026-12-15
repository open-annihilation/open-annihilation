# Kingdoms battle room

Target `oa-kingdoms-netgame-lobby`, header `oa/kingdoms/netgame/lobby.hpp`, namespace `oa::kingdoms::netgame::lobby`.

The library is the battle room a network game starts from. The dialogs are in `src/net-lobby-01.cpp` with the header `lobby/battle_room.hpp`. Twelve routines are named there and have no body yet. One routine has no name and is not declared. `not_implemented_routines()` returns the twelve names. `not_implemented` prints `not implemented:` and the name, then ends the program.

`colour_free_mark` is the mark stored for a colour no seat holds. It equals the seat count.

`kingdoms-netgame-lobby` prints the twelve names and checks that mark. It also checks that a call ends the program and names the routine.

## Player roster

`lobby/roster.hpp` and `src/net-lobby-02.cpp` manage the seats in `KingdomsGame`.
`net_reset_player_roster` keeps all eleven player-info references and gives
the seats numbered names. `net_init_named_seat` prepares one playing seat
and chooses its name according to the controller and mission.
`net_load_seat_controllers` opens just the ten playing accounts in the saved
game bank. A computer can take its name from the saved side when Name is absent.

The match supplies `RosterHooks` for player info, controller changes, mission
kind, localised strings and chat. A missing call stops the game when reached.
`kingdoms-netgame-lobby-roster` checks the changes to seats and info blocks,
the order of controller changes, the name limits and the saved account walk.
