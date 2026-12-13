# Kingdoms battle room

Target `oa-kingdoms-netgame-lobby`, header `oa/kingdoms/netgame/lobby.hpp`, namespace `oa::kingdoms::netgame::lobby`.

The library is the battle room a network game starts from. One unit, `src/net-lobby-01.cpp`, with its header `lobby/battle_room.hpp`. Twelve routines are named there and have no body yet. One routine has no name and is not declared. `not_implemented_routines()` returns the twelve names. `not_implemented` prints `not implemented:` and the name, then ends the program.

`colour_free_mark` is the mark stored for a colour no seat holds. It equals the seat count.

`kingdoms-netgame-lobby` prints the twelve names and checks that mark. It also checks that a call ends the program and names the routine.
